/* My own additions to dwl (included after mirror.h in dwl.c), like mine.c
 * in my dwm. */

/* Gaps for a layout, the way vanitygaps' tile() does them: outer gaps off
 * for a lone window (smartgaps), everything off after togglegaps. */
static void
layoutgaps(Monitor *m, unsigned int n, int *ov, int *oh, int *iv, int *ih)
{
	int oe = enablegaps, ie = enablegaps;

	if (smartgaps && n == 1)
		oe = 0;
	*ov = m->gappov * oe;
	*oh = m->gappoh * oe;
	*iv = m->gappiv * ie;
	*ih = m->gappih * ie;
}

/* "rows", for the rotated (portrait) monitor: two rows, one window in
 * each; the 3rd window splits the bottom one in half, the 4th splits the
 * top one, and so on, alternating. Windows never jump between rows when
 * another one opens:
 *   2: [1] / [2]    3: [1] / [2|3]    4: [1|4] / [2|3]    5: [1|4] / [2|3|5] */
static int
rows_istop(unsigned int i)
{
	return i == 0 || (i >= 3 && i % 2 == 1);
}

void
rows(Monitor *m)
{
	unsigned int i, n = 0, ntop = 0, nbot = 0, ti = 0, bi = 0, cnt, k;
	int ov, oh, iv, ih, x, y, w, h, th, bh, cw, cx, top;
	Client *c;

	wl_list_for_each(c, &clients, link)
		if (VISIBLEON(c, m) && !c->isfloating && !c->isfullscreen)
			n++;
	if (n == 0)
		return;
	for (i = 0; i < n; i++) {
		if (rows_istop(i))
			ntop++;
		else
			nbot++;
	}

	layoutgaps(m, n, &ov, &oh, &iv, &ih);
	x = m->w.x + ov;
	y = m->w.y + oh;
	w = m->w.width - 2 * ov;
	h = m->w.height - 2 * oh;
	th = nbot ? (h - ih) / 2 : h; /* top row height */
	bh = h - ih - th;

	i = 0;
	wl_list_for_each(c, &clients, link) {
		if (!VISIBLEON(c, m) || c->isfloating || c->isfullscreen)
			continue;
		top = rows_istop(i);
		cnt = top ? ntop : nbot;
		k = top ? ti++ : bi++;
		cw = (w - iv * (int)(cnt - 1)) / (int)cnt;
		cx = x + (int)k * (cw + iv);
		if (k == cnt - 1)
			cw = x + w - cx; /* the last one takes the rounding rest */
		resize(c, (struct wlr_box){ .x = cx, .y = top ? y : y + th + ih,
				.width = cw, .height = top ? th : bh }, 0);
		i++;
	}
}

/* Super+drag like Hyprland: a tiled window follows the mouse while it's
 * dragged (floating, so it stays on top), and when it's let go over
 * another tiled window it takes that window's place in the tiling order:
 * before it over its first half (left half of a wide window, top half of
 * a tall one), after it over the second. Let go anywhere else, it goes
 * back into the tiling where it was, or on the monitor it was dropped on.
 * Floating windows just move, as before (moveresize). */
static int dragtiled; /* the window being moved was tiled */

void
movetile(const Arg *arg)
{
	Client *c = NULL;

	xytonode(cursor->x, cursor->y, NULL, &c, NULL, NULL, NULL);
	dragtiled = c && !c->isfloating && !c->isfullscreen
		&& c->mon && c->mon->lt[c->mon->sellt]->arrange;
	moveresize(arg);
	if (cursor_mode != CurMove)
		dragtiled = 0;
}

/* Called from buttonpress() when the drag ends, after the window has been
 * moved to the monitor under the cursor. */
static void
droptiled(Client *c)
{
	Client *t = NULL, *it;
	int before;

	if (!dragtiled || !c)
		return;
	dragtiled = 0;

	wl_list_for_each(it, &clients, link) {
		if (it == c || !VISIBLEON(it, c->mon) || it->isfloating || it->isfullscreen)
			continue;
		if (wlr_box_contains_point(&it->geom, cursor->x, cursor->y)) {
			t = it;
			break;
		}
	}
	if (t) {
		before = t->geom.width >= t->geom.height
			? cursor->x < t->geom.x + t->geom.width / 2
			: cursor->y < t->geom.y + t->geom.height / 2;
		wl_list_remove(&c->link);
		wl_list_insert(before ? t->link.prev : &t->link, &c->link);
	}
	setfloating(c, 0); /* back into the tiling, which arranges */
}

/* Border colors from the wallpaper. awesome-colors (nixos repo) renders
 * ~/.cache/awesome/dwl-colors with matugen, one "<name> <rrggbbaa>" per
 * line (border, focus, urgent), and sends dwl SIGUSR1; dwl also reads it
 * at startup. config.h's colors are the fallback. */
static void
loadcolors(void)
{
	char path[PATH_MAX], name[16];
	const char *home = getenv("HOME");
	unsigned int hex;
	float *dst;
	FILE *f;

	if (!home)
		return;
	snprintf(path, sizeof(path), "%s/.cache/awesome/dwl-colors", home);
	if (!(f = fopen(path, "r")))
		return;
	while (fscanf(f, "%15s %x", name, &hex) == 2) {
		dst = !strcmp(name, "border") ? bordercolor
			: !strcmp(name, "focus") ? focuscolor
			: !strcmp(name, "urgent") ? urgentcolor : NULL;
		if (!dst)
			continue;
		dst[0] = (float)((hex >> 24) & 0xff) / 255.0f;
		dst[1] = (float)((hex >> 16) & 0xff) / 255.0f;
		dst[2] = (float)((hex >> 8) & 0xff) / 255.0f;
		dst[3] = (float)(hex & 0xff) / 255.0f;
	}
	fclose(f);
}

/* SIGUSR1 (from dwl's event loop, so not in a signal handler): reload the
 * colors and repaint every window's border. */
static int
reloadcolors(int signo, void *data)
{
	Client *c, *sel = focustop(selmon);

	loadcolors();
	wl_list_for_each(c, &clients, link) {
		if (!c->border) /* not mapped yet, or unmanaged: no border */
			continue;
		client_set_border_color(c, c->isurgent ? urgentcolor
				: c == sel ? focuscolor : bordercolor);
	}
	return 0;
}

/* Games (X11 through Wine) made fullscreen by a rule ignored the mouse:
 * the rule fullscreens the window as it maps, before Wine has settled
 * where it is, and clicks then missed. Toggling fullscreen off and on
 * later (Super+F twice) fixed it, so dwl does that once by itself, a
 * second after such a window maps. */
static Client *refullscreenc;
static struct wl_event_source *refullscreentimer;

static int
refullscreen(void *data)
{
	Client *c = refullscreenc;

	refullscreenc = NULL;
	if (!c || !c->isfullscreen || !client_surface(c)->mapped)
		return 0;
	setfullscreen(c, 0);
	setfullscreen(c, 1);
	return 0;
}

/* Called from mapnotify(); unmapnotify() forgets the client. */
static void
queuerefullscreen(Client *c)
{
	if (!client_is_x11(c) || !c->isfullscreen)
		return;
	if (!refullscreentimer)
		refullscreentimer = wl_event_loop_add_timer(event_loop, refullscreen, NULL);
	refullscreenc = c;
	wl_event_source_timer_update(refullscreentimer, 1000);
}

/* Center new floating windows. dwl places them where the client says, but
 * Wayland clients can't say (they're all at 0,0 of the whole layout), and
 * with DP-1 starting 439 px down that put them up and to the left, partly
 * off screen. Dialogs center over their parent window instead. An X11
 * window keeps a position it asked for if it fits on its monitor, except
 * launchers (below), which like to ask for the top left corner. */
static void
centerfloating(Client *c, Client *p)
{
	struct wlr_box *area, b;

	if (!c->mon || !c->isfloating || c->isfullscreen)
		return;
	area = &c->mon->w;
	b = c->geom;
	if (client_is_x11(c) && !c->islauncher && b.x >= area->x && b.y >= area->y
			&& b.x + b.width <= area->x + area->width
			&& b.y + b.height <= area->y + area->height)
		return;
	if (p && p->mon == c->mon) {
		b.x = p->geom.x + (p->geom.width - b.width) / 2;
		b.y = p->geom.y + (p->geom.height - b.height) / 2;
	} else {
		b.x = area->x + (area->width - b.width) / 2;
		b.y = area->y + (area->height - b.height) / 2;
	}
	/* keep it on the monitor (its top-left corner, if it's bigger) */
	b.x = MAX(area->x, MIN(b.x, area->x + area->width - b.width));
	b.y = MAX(area->y, MIN(b.y, area->y + area->height - b.height));
	resize(c, b, 0);
}

/* Launchers. A game's launcher or splash screen has the same app_id as the
 * game (steam_app_*), so the rule that makes games fullscreen stretched it
 * too. What tells them apart is the size: a launcher opens clearly smaller
 * than the monitor. Those float at their own size in the middle instead.
 * If one turns out to be the game after all (it asks for fullscreen, or
 * grows to the monitor's size), it goes fullscreen then. */
static int
coversmonitor(int width, int height, Monitor *m)
{
	return width >= m->m.width * 9 / 10 && height >= m->m.height * 9 / 10;
}

/* Called from applyrules(), before the window is given a size. */
static int
islauncherwindow(Client *c, const char *appid, Monitor *m)
{
	size_t i;

	if (!m || !client_is_x11(c) || c->isfullscreen || client_wants_fullscreen(c)
			|| coversmonitor(c->geom.width, c->geom.height, m))
		return 0;
	for (i = 0; i < LENGTH(mirrorgames); i++) {
		if (!fnmatch(mirrorgames[i], appid, 0)) {
			clock_gettime(CLOCK_MONOTONIC, &c->mapped);
			return 1;
		}
	}
	return 0;
}

#ifdef XWAYLAND
/* Called from configurex11(): a launcher asks for a new size or position.
 * Returns 1 if that was handled here. */
static int
configurelauncher(Client *c, struct wlr_xwayland_surface_configure_event *event)
{
	struct wlr_box b = c->geom;
	struct timespec now;

	if (!c->islauncher || !c->mon || c == grabc)
		return 0;
	if (c->isfullscreen) {
		resize(c, c->mon->m, 0);
		return 1;
	}
	if (coversmonitor(event->width, event->height, c->mon)) {
		c->islauncher = 0;
		setfloating(c, 0);
		setfullscreen(c, 1);
		queuerefullscreen(c);
		return 1;
	}
	/* A new size: stay centered where it is. Otherwise it's moving itself,
	 * which is fine (dragged by its own title bar), but not while it's
	 * opening: Wine likes to repeat the position it wanted at first. */
	b.width = event->width + 2 * (int)c->bw;
	b.height = event->height + 2 * (int)c->bw;
	b.x += (c->geom.width - b.width) / 2;
	b.y += (c->geom.height - b.height) / 2;
	clock_gettime(CLOCK_MONOTONIC, &now);
	if (b.width == c->geom.width && b.height == c->geom.height
			&& now.tv_sec - c->mapped.tv_sec > 2) {
		b.x = event->x - (int)c->bw;
		b.y = event->y - (int)c->bw;
	}
	resize(c, b, 0);
	return 1;
}
#endif
