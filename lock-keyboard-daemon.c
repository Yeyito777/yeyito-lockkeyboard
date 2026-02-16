/*
 * lock-keyboard-daemon
 *
 * Grabs the X keyboard, lights up the caps lock LED as indicator,
 * and waits for Shift+F13 to release. Uses direct evdev writes
 * for instant LED control (required because keyd manages the LED
 * via sysfs and would reset it otherwise).
 *
 * keyd remaps ESC to F13 at the evdev level (keycode 191 in X).
 *
 * Requires: user in 'input' group (for /dev/input/eventX write access)
 */

#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

static Display *dpy;
static int evdev_fd = -1;

static void led_set(int on)
{
	if (evdev_fd < 0)
		return;
	struct input_event ev = {
		.type = EV_LED,
		.code = LED_CAPSL,
		.value = on,
	};
	write(evdev_fd, &ev, sizeof(ev));
}

static void cleanup(int sig)
{
	(void)sig;
	if (dpy) {
		XUngrabKeyboard(dpy, CurrentTime);
		XCloseDisplay(dpy);
	}
	led_set(0);
	if (evdev_fd >= 0)
		close(evdev_fd);
	exit(0);
}

/* Find /dev/input/eventX for the first keyboard with a capslock LED */
static int find_keyboard_evdev(void)
{
	DIR *dir = opendir("/sys/class/leds");
	if (!dir)
		return -1;

	struct dirent *ent;
	while ((ent = readdir(dir))) {
		/* Match inputN::capslock but skip keyd virtual keyboard */
		int input_num;
		if (sscanf(ent->d_name, "input%d::capslock", &input_num) != 1)
			continue;

		char name_path[256];
		snprintf(name_path, sizeof(name_path),
			 "/sys/class/input/input%d/name", input_num);

		FILE *f = fopen(name_path, "r");
		if (!f)
			continue;

		char name[128] = {0};
		fgets(name, sizeof(name), f);
		fclose(f);

		/* Skip keyd's virtual keyboard */
		if (strstr(name, "keyd"))
			continue;

		/* Find the eventX node for this input device */
		char input_dir[256];
		snprintf(input_dir, sizeof(input_dir),
			 "/sys/class/input/input%d", input_num);

		DIR *idir = opendir(input_dir);
		if (!idir)
			continue;

		struct dirent *ient;
		while ((ient = readdir(idir))) {
			int event_num;
			if (sscanf(ient->d_name, "event%d", &event_num) == 1) {
				closedir(idir);
				closedir(dir);
				char dev_path[64];
				snprintf(dev_path, sizeof(dev_path),
					 "/dev/input/event%d", event_num);
				return open(dev_path, O_WRONLY);
			}
		}
		closedir(idir);
	}
	closedir(dir);
	return -1;
}

int main(void)
{
	int lockfd = open("/tmp/lock-keyboard-daemon.lock", O_CREAT | O_WRONLY, 0644);
	if (lockfd < 0 || flock(lockfd, LOCK_EX | LOCK_NB) < 0)
		return 0;

	dpy = XOpenDisplay(NULL);
	if (!dpy) {
		fprintf(stderr, "lock-keyboard: cannot open display\n");
		return 1;
	}

	evdev_fd = find_keyboard_evdev();
	if (evdev_fd < 0)
		fprintf(stderr, "lock-keyboard: cannot open evdev for LED control\n");

	signal(SIGTERM, cleanup);
	signal(SIGINT, cleanup);

	Window root = DefaultRootWindow(dpy);
	int ret;
	while ((ret = XGrabKeyboard(dpy, root, True, GrabModeAsync, GrabModeAsync,
				    CurrentTime)) != GrabSuccess) {
		usleep(10000); /* 10ms — wait for dwm's active grab to end */
	}

	led_set(1);

	XEvent ev;
	while (1) {
		XNextEvent(dpy, &ev);
		if (ev.type != KeyPress)
			continue;

		KeySym ksym = XLookupKeysym(&ev.xkey, 0);
		if (ksym == XK_F13 && (ev.xkey.state & ShiftMask))
			break;
	}

	cleanup(0);
	return 0;
}
