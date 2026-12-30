/* Native output mirroring: an output named in mirrorrules[] (config.h) shows
 * exactly what its source monitor shows, rendered straight from the scene at
 * the mirror's own mode and refresh rate. Nothing is captured or copied: the
 * mirror is a second view of the source's part of the scene.
 *
 * The mirror is deliberately not a monitor. It isn't in the output layout,
 * so clients never see it as a wl_output, bars don't put a panel on it,
 * windows can't be tiled onto it, and the cursor can't wander into it. It
 * gets its own cursor instead, with the same image as the real one, moved
 * along with it while the pointer is over the source. wlr_cursor needs an
 * output layout, so each mirror has a private one, made for a wl_display no
 * client connects to: a layout announces its outputs on its display.
 *
 * wlroots gives each surface a "primary output" (for frame callbacks,
 * presentation feedback and direct scanout): the output it overlaps most,
 * and on a tie the later one in the scene's output list. A mirror ties with
 * its source everywhere, so the mirror is kept earlier in that list; the
 * source keeps pacing its windows (e.g. 165 Hz) and can still scan out
 * fullscreen games directly. */

typedef struct {
	struct wl_list link;
	struct wlr_output *output;
	struct wlr_scene_output *scene_output;
	struct wlr_output_layout *layout; /* just this output, for the cursor */
	struct wlr_cursor *cursor;
	const char *source; /* name of the output it mirrors */
	struct wl_listener frame;
	struct wl_listener destroy;
	struct wl_listener request_state;
	struct wlr_output *scanoutlocked; /* the source we hold the lock on, see below */
} Mirror;

static struct wl_list mirrors; /* Mirror.link */
static struct wl_display *mirrordpy; /* never has clients, see above */

#define MIRROROFF -10000 /* where a hidden mirror cursor is parked */

/* While an output is mirrored, its direct scanout is locked off (wlroots'
 * wlr_output_lock_attach_render, documented for screen capture). With
 * direct scanout a fullscreen game's buffers go straight to the source's
 * display, and the mirror, rendering the same buffers at its own pace,
 * showed broken pixels along the bottom of the stream once a game ran.
 * Rendered normally, the source composites each frame first, which costs
 * a GPU copy. Super+F6 toggles this (togglemirrorscanout) to compare. */
static int mirrorscanoutlock = 1;

static Monitor *
mirrorsource(Mirror *mi)
{
	Monitor *m;
	wl_list_for_each(m, &mons, link)
		if (m->wlr_output->enabled && !strcmp(m->wlr_output->name, mi->source))
			return m;
	return NULL;
}

static void
mirrorframe(struct wl_listener *listener, void *data)
{
	Mirror *mi = wl_container_of(listener, mi, frame);
	struct timespec now;

	if (!wlr_scene_output_needs_frame(mi->scene_output))
		return;
	wlr_scene_output_commit(mi->scene_output, NULL);
	clock_gettime(CLOCK_MONOTONIC, &now);
	wlr_scene_output_send_frame_done(mi->scene_output, &now);
}

/* The backend asks for a new state, e.g. a nested (X11/Wayland) output
 * window that was resized: accept it, like requestmonstate() does. */
static void
mirrorrequeststate(struct wl_listener *listener, void *data)
{
	Mirror *mi = wl_container_of(listener, mi, request_state);
	struct wlr_output_event_request_state *event = data;
	wlr_output_commit_state(mi->output, event->state);
}

/* Move this mirror's scanout lock to `out` (NULL: none). A source that
 * was destroyed takes its lock with it, so the old one is only unlocked if
 * it's still one of dwl's monitors (disabled ones stay in mons). */
static void
mirrorlockscanout(Mirror *mi, struct wlr_output *out)
{
	Monitor *m;

	if (mi->scanoutlocked == out)
		return;
	if (mi->scanoutlocked) {
		wl_list_for_each(m, &mons, link) {
			if (m->wlr_output == mi->scanoutlocked) {
				wlr_output_lock_attach_render(m->wlr_output, false);
				break;
			}
		}
	}
	if (out)
		wlr_output_lock_attach_render(out, true);
	mi->scanoutlocked = out;
}

static void
mirrordestroy(struct wl_listener *listener, void *data)
{
	/* wlroots destroys the scene output with the output itself. */
	Mirror *mi = wl_container_of(listener, mi, destroy);
	mirrorlockscanout(mi, NULL);
	wl_list_remove(&mi->frame.link);
	wl_list_remove(&mi->destroy.link);
	wl_list_remove(&mi->request_state.link);
	wl_list_remove(&mi->link);
	wlr_cursor_destroy(mi->cursor);
	wlr_output_layout_destroy(mi->layout);
	free(mi);
}

/* Keep the mirror ahead of its source in the scene's output list (see the
 * top of this file). wlroots keeps that list sorted by an internal index,
 * and a new scene output takes the lowest free one: recreating the mirror
 * first, then the source, puts the mirror ahead. */
static void
mirrorfixorder(Mirror *mi, Monitor *src)
{
	struct wlr_scene_output *so;

	wl_list_for_each(so, &scene->outputs, link) {
		if (so == mi->scene_output)
			return; /* already ahead */
		if (so == src->scene_output)
			break;
	}
	wlr_scene_output_destroy(src->scene_output);
	wlr_scene_output_destroy(mi->scene_output);
	mi->scene_output = wlr_scene_output_create(scene, mi->output);
	src->scene_output = wlr_scene_output_create(scene, src->wlr_output);
	wlr_scene_output_set_position(src->scene_output, src->m.x, src->m.y);
}

/* Called from updatemons() whenever the layout changes. */
static void
placemirrors(void)
{
	Mirror *mi;
	Monitor *src;

	wl_list_for_each(mi, &mirrors, link) {
		src = mirrorsource(mi);
		mirrorlockscanout(mi, src && mirrorscanoutlock ? src->wlr_output : NULL);
		if (!src) {
			/* Source gone or off: show an empty spot of the scene */
			wlr_scene_output_set_position(mi->scene_output, -1000000, -1000000);
			continue;
		}
		mirrorfixorder(mi, src);
		wlr_scene_output_set_position(mi->scene_output, src->m.x, src->m.y);
	}
}

/* Super+F6: direct scanout on mirrored outputs back on/off (see the lock
 * above), for comparing on stream. */
static void
togglemirrorscanout(const Arg *arg)
{
	mirrorscanoutlock = !mirrorscanoutlock;
	placemirrors();
}

/* Did an app choose the real cursor's image (or hide it), or is it dwl's
 * own default arrow? */
static int cursorfromapp;

/* Is a game (mirrorgames[] in config.h) on screen on this monitor? */
static int
mirrorhasgame(Monitor *m)
{
	Client *c;
	const char *appid;
	size_t i;

	wl_list_for_each(c, &clients, link) {
		if (!VISIBLEON(c, m) || !(appid = client_get_appid(c)))
			continue;
		for (i = 0; i < LENGTH(mirrorgames); i++)
			if (!fnmatch(mirrorgames[i], appid, 0))
				return 1;
	}
	return 0;
}

/* Called from motionnotify(), also when windows or tags change: the
 * mirror's cursor follows the real one while it's over the source, and is
 * parked off screen when it isn't. While a game is on screen, only a cursor
 * set by an app (the game's own) shows, never dwl's arrow. */
static void
movemirrorcursors(void)
{
	Mirror *mi;
	Monitor *src;

	wl_list_for_each(mi, &mirrors, link) {
		src = mirrorsource(mi);
		if (!src || !wlr_box_contains_point(&src->m, cursor->x, cursor->y)
				|| (!cursorfromapp && mirrorhasgame(src)))
			wlr_cursor_warp_closest(mi->cursor, NULL, MIRROROFF, MIRROROFF);
		else
			wlr_cursor_warp_closest(mi->cursor, NULL,
					cursor->x - src->m.x, cursor->y - src->m.y);
	}
}

/* These set the image of the real cursor and of the mirrors' together. A
 * NULL surface is an app hiding the cursor. */
static void
setcursorsurface(struct wlr_surface *surface, int32_t hx, int32_t hy)
{
	Mirror *mi;

	wlr_cursor_set_surface(cursor, surface, hx, hy);
	wl_list_for_each(mi, &mirrors, link)
		wlr_cursor_set_surface(mi->cursor, surface, hx, hy);
	cursorfromapp = 1;
	movemirrorcursors();
}

static void
setcursorname(const char *name, int fromapp)
{
	Mirror *mi;

	wlr_cursor_set_xcursor(cursor, cursor_mgr, name);
	wl_list_for_each(mi, &mirrors, link)
		wlr_cursor_set_xcursor(mi->cursor, cursor_mgr, name);
	if (cursorfromapp != fromapp) {
		cursorfromapp = fromapp;
		movemirrorcursors();
	}
}

/* Called from createmon() right after the output's renderer is set up.
 * Returns 1 if the output is a mirror (and so not a monitor). Its mode,
 * refresh rate, transform and scale come from its monrules[] entry. */
static int
createmirror(struct wlr_output *wlr_output)
{
	const MirrorRule *mr;
	const MonitorRule *r;
	struct wlr_output_state state;
	struct wlr_output_mode *mode;
	Mirror *mi;

	for (mr = mirrorrules; mr < END(mirrorrules); mr++)
		if (!strcmp(wlr_output->name, mr->output))
			break;
	if (mr == END(mirrorrules))
		return 0;

	wlr_output_state_init(&state);
	for (r = monrules; r < END(monrules); r++) {
		if (r->name && !strstr(wlr_output->name, r->name))
			continue;
		wlr_output_state_set_scale(&state, r->scale);
		wlr_output_state_set_transform(&state, r->rr);
		wlr_output_state_set_adaptive_sync_enabled(&state, r->adaptive);
		if (r->mode == -1) {
			setrulemode(&state, wlr_output, r);
		} else if (!wl_list_empty(&wlr_output->modes)) {
			mode = wl_container_of(wlr_output->modes.next, mode, link);
			for (int j = 0; j < r->mode; j++)
				mode = wl_container_of(mode->link.next, mode, link);
			wlr_output_state_set_mode(&state, mode);
		}
		break;
	}
	wlr_output_state_set_enabled(&state, 1);
	wlr_output_commit_state(wlr_output, &state);
	wlr_output_state_finish(&state);

	mi = ecalloc(1, sizeof(*mi));
	mi->output = wlr_output;
	mi->source = mr->source;
	mi->scene_output = wlr_scene_output_create(scene, wlr_output);
	if (!mirrordpy && !(mirrordpy = wl_display_create()))
		die("couldn't create the mirrors' wl_display");
	mi->layout = wlr_output_layout_create(mirrordpy);
	mi->cursor = wlr_cursor_create();
	wlr_cursor_attach_output_layout(mi->cursor, mi->layout);
	/* Lets it be moved off the output, to hide it */
	wlr_cursor_map_to_region(mi->cursor, &(struct wlr_box){
			MIRROROFF, MIRROROFF, -2 * MIRROROFF, -2 * MIRROROFF});
	wlr_output_layout_add(mi->layout, wlr_output, 0, 0);
	wlr_cursor_set_xcursor(mi->cursor, cursor_mgr, "default");
	LISTEN(&wlr_output->events.frame, &mi->frame, mirrorframe);
	LISTEN(&wlr_output->events.destroy, &mi->destroy, mirrordestroy);
	LISTEN(&wlr_output->events.request_state, &mi->request_state, mirrorrequeststate);
	wl_list_insert(&mirrors, &mi->link);

	placemirrors();
	movemirrorcursors();
	return 1;
}
