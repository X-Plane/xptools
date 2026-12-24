// Gives a headless KWin a mouse and moves it once, as Qt opens no popup on Wayland before a program has had real input.
//
//		cc fake_pointer.c -o fake_pointer -lwayland-client
//
// Start KWin with KWIN_WAYLAND_NO_PERMISSION_CHECKS=1, then this in the background with WAYLAND_DISPLAY set. It prints "ready",
// and stays until KWin ends, as the mouse goes with it. The name of the display must start with "wl-": never the user's own.

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wayland-client.h>

// KWin's fake-input.xml. Only the two requests that are used here have their real signature.
static const struct wl_interface *	kTypes[3];
static const struct wl_message		kRequests[] = {
	{ "authenticate", "ss", kTypes }, { "", "", kTypes }, { "", "", kTypes }, { "", "", kTypes }, { "", "", kTypes },
	{ "", "", kTypes }, { "", "", kTypes }, { "", "", kTypes }, { "", "", kTypes }, { "pointer_motion_absolute", "3ff", kTypes } };
static const struct wl_interface	kFakeInput = { "org_kde_kwin_fake_input", 3, 10, kRequests, 0, NULL };

static struct wl_proxy *			sInput;

static void	Global(void * data, struct wl_registry * r, uint32_t name, const char * interface, uint32_t version)
{
	if (!strcmp(interface, kFakeInput.name) && version >= 3)
		sInput = wl_registry_bind(r, name, &kFakeInput, 3);
}
static void	GlobalRemove(void * data, struct wl_registry * r, uint32_t name) { }

int main(void)
{
	static const struct wl_registry_listener listener = { Global, GlobalRemove };
	const char * name = getenv("WAYLAND_DISPLAY");
	if (!name || strncmp(name, "wl-", 3))
	{
		fprintf(stderr, "fake_pointer: WAYLAND_DISPLAY must start with wl-\n");
		return 2;
	}
	struct wl_display * d = wl_display_connect(name);
	if (!d)
	{
		fprintf(stderr, "fake_pointer: no compositor at %s\n", name);
		return 3;
	}
	wl_registry_add_listener(wl_display_get_registry(d), &listener, NULL);
	wl_display_roundtrip(d);
	if (!sInput)
	{
		fprintf(stderr, "fake_pointer: no fake input here. Was KWin started with KWIN_WAYLAND_NO_PERMISSION_CHECKS=1?\n");
		return 4;
	}
	wl_proxy_marshal(sInput, 0, "fake_pointer", "tests");
	wl_proxy_marshal(sInput, 9, wl_fixed_from_int(960), wl_fixed_from_int(540));		// where new windows open
	if (wl_display_roundtrip(d) < 0)
	{
		fprintf(stderr, "fake_pointer: the compositor refused\n");
		return 5;
	}
	puts("ready");
	fflush(stdout);
	while (wl_display_dispatch(d) >= 0) ;
	return 0;
}
