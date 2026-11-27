/* Native output mirroring: an output named in mirrorrules[] (config.h) shows
 * exactly what its source monitor shows, rendered straight from the scene at
 * the mirror's own mode and refresh rate. Nothing is captured or copied: the
 * mirror is a second view of the source's part of the scene.
 *
 * The mirror is deliberately not a monitor. It isn't in the output layout,
 * so clients never see it as a wl_output, bars don't put a panel on it,
 * windows can't be tiled onto it, and the cursor can't wander into it. It
 * gets its own hardware cursor instead, moved along with the real one while
 * the pointer is over the source.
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
	struct wlr_output_cursor *cursor;
	const char *source; /* name of the output it mirrors */
	int cursor_shown;
	struct wl_listener frame;
	struct wl_listener destroy;
	struct wl_listener request_state;
} Mirror;

static struct wl_list mirrors; /* Mirror.link */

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

static void
mirrordestroy(struct wl_listener *listener, void *data)
{
	/* wlroots destroys the scene output and the output cursor with the
	 * output itself. */
	Mirror *mi = wl_container_of(listener, mi, destroy);
	wl_list_remove(&mi->frame.link);
	wl_list_remove(&mi->destroy.link);
	wl_list_remove(&mi->request_state.link);
	wl_list_remove(&mi->link);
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
		if (!(src = mirrorsource(mi))) {
			/* Source gone or off: show an empty spot of the scene */
			wlr_scene_output_set_position(mi->scene_output, -1000000, -1000000);
			continue;
		}
		mirrorfixorder(mi, src);
		wlr_scene_output_set_position(mi->scene_output, src->m.x, src->m.y);
	}
}

/* Called from motionnotify(): the mirror's cursor follows the real one
 * while it's over the source, and hides otherwise. Always the default
 * arrow for now, whatever shape the client asked for. */
static void
movemirrorcursors(void)
{
	Mirror *mi;
	Monitor *src;
	struct wlr_xcursor *xc;
	struct wlr_xcursor_image *img;

	wl_list_for_each(mi, &mirrors, link) {
		src = mirrorsource(mi);
		if (!src || !wlr_box_contains_point(&src->m, cursor->x, cursor->y)) {
			if (mi->cursor_shown) {
				wlr_output_cursor_set_buffer(mi->cursor, NULL, 0, 0);
				mi->cursor_shown = 0;
			}
			continue;
		}
		if (!mi->cursor_shown) {
			wlr_xcursor_manager_load(cursor_mgr, 1);
			if (!(xc = wlr_xcursor_manager_get_xcursor(cursor_mgr, "default", 1)))
				continue;
			img = xc->images[0];
			wlr_output_cursor_set_buffer(mi->cursor, wlr_xcursor_image_get_buffer(img),
					img->hotspot_x, img->hotspot_y);
			mi->cursor_shown = 1;
		}
		wlr_output_cursor_move(mi->cursor, cursor->x - src->m.x, cursor->y - src->m.y);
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
			wlr_output_state_set_custom_mode(&state, r->resx, r->resy,
					(int)(r->rate > 0 ? r->rate * 1000 : 0));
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
	mi->cursor = wlr_output_cursor_create(wlr_output);
	LISTEN(&wlr_output->events.frame, &mi->frame, mirrorframe);
	LISTEN(&wlr_output->events.destroy, &mi->destroy, mirrordestroy);
	LISTEN(&wlr_output->events.request_state, &mi->request_state, mirrorrequeststate);
	wl_list_insert(&mirrors, &mi->link);

	placemirrors();
	return 1;
}
