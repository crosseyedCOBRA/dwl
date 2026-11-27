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
