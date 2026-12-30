/* My dwl config: config.def.h with the dwl-patches applied, then made my
 * own. Keys follow my dwm (~/src/dwm/config.h), monitors follow Hyprland's
 * (hyprland/hyprland.lua in the nixos repo). */

/* Taken from https://github.com/djpohly/dwl/issues/466 */
#define COLOR(hex)    { ((hex >> 24) & 0xFF) / 255.0f, \
                        ((hex >> 16) & 0xFF) / 255.0f, \
                        ((hex >> 8) & 0xFF) / 255.0f, \
                        (hex & 0xFF) / 255.0f }
/* appearance */
static const int sloppyfocus               = 1;  /* focus follows mouse */
static const int bypass_surface_visibility = 0;  /* 1 means idle inhibitors will disable idle tracking even if it's surface isn't visible  */
static const int smartgaps                 = 0;  /* 1 means no outer gap when there is only one window */
static const int monoclegaps               = 0;  /* 1 means outer gaps in monocle layout */
static const unsigned int borderpx         = 2;  /* border pixel of windows */
static const unsigned int gappih           = 8;  /* horiz inner gap between windows */
static const unsigned int gappiv           = 8;  /* vert inner gap between windows */
static const unsigned int gappoh           = 4;  /* horiz outer gap between windows and screen edge */
static const unsigned int gappov           = 4;  /* vert outer gap between windows and screen edge */
static const char *cursor_theme            = "Bibata-Modern-Ice";
static const char cursor_size[]            = "24"; /* Make sure it's a valid integer, otherwise things will break */
static const unsigned int snap             = 32; /* snap pixel */
static const float rootcolor[]             = COLOR(0x131318ff);
/* Border colors: these are the fallback; dwl takes the wallpaper's from
 * ~/.cache/awesome/dwl-colors (loadcolors() in mine.h). Not const for that. */
static float bordercolor[]                 = COLOR(0x46464fff);
static float focuscolor[]                  = COLOR(0xbfc2ffff);
static float urgentcolor[]                 = COLOR(0xffb4abff);
/* This conforms to the xdg-protocol. Set the alpha to zero to restore the old behavior */
static const float fullscreen_bg[]         = {0.0f, 0.0f, 0.0f, 1.0f}; /* You can also use glsl colors */
/* rounded corners (scenefx), 8 px like my picom setup; shadows off */
static const int corner_radius             = 8;  /* radius of the corners of window contents, 0 disables them */
static const int corner_radius_only_floating = 0; /* 1 means only floating windows have rounded corners */
static const int shadow_sigma              = 0;  /* blur sigma and size of window shadows, 0 disables them (off, my pick) */
static const float shadow_color[]          = COLOR(0x00000080);

#define SCRATCHPAD_COUNT 3
/* tagging - TAGCOUNT must be no greater than 31 */
#define TAGCOUNT (9)

/* logging */
static int log_level = WLR_ERROR;

/* Autostart: each program is its argv, ended by NULL. */
static const char *const autostart[] = {
	"dwl-session-guard", NULL, /* stops the session's services when dwl quits (nixos repo) */
	NULL /* terminate */
};

/* app_id is a glob (* and ?; for X apps under XWayland it's the window
 * class), title matches anywhere in the window's, monitor is an output
 * name. Apps on their own monitor and tag, like Hyprland's workspace
 * rules; they open there without switching the view. Steam games open
 * fullscreen on the main monitor, on whatever tag it shows. */
static const Rule rules[] = {
	/* app_id                          title  tags mask  isfloating  monitor  isfullscreen */
	{ "org.pulseaudio.pavucontrol",    NULL,  0,         1,          NULL,    0 },
	{ "steam",                         NULL,  1 << 0,    0,          "DP-1",  0 },
	{ "steam_app_*",                   NULL,  0,         0,          "DP-1",  1 },
	{ "*vesktop*",                     NULL,  1 << 0,    0,          "DP-2",  0 },
	{ "*music.youtube.com*",           NULL,  1 << 6,    0,          "DP-1",  0 },
};

/* layout(s) */
static const Layout layouts[] = {
	/* symbol     arrange function */
	{ "tile",      tile },
	{ "floating",  NULL },    /* no layout function means floating behavior */
	{ "max",       monocle },
	{ "dwindle",   dwindle },
	{ "rows",      rows },    /* mine.h: two rows, for the portrait monitor */
};

/* monitors: the same layout as Hyprland's. Main monitor DP-1 at 165 Hz,
 * DP-2 rotated (portrait) to its right, DP-3 right of that; the rotated one
 * is 1920 tall, so the others sit 439 px down to center them. HDMI-A-1
 * mirrors DP-1 (mirrorrules below); its entry here only sets its mode.
 * mode -1 picks the monitor's own mode for resx x resy at rate (see
 * setrulemode() in dwl.c). FreeSync (adaptive) is off on the desktop; the
 * fullscreenadaptivesync patch turns it on for fullscreen windows. */
/* (x=-1, y=-1) is reserved as an "autoconfigure" monitor position indicator
 * WARNING: negative values other than (-1, -1) cause problems with Xwayland clients due to
 * https://gitlab.freedesktop.org/xorg/xserver/-/issues/899 */
static const MonitorRule monrules[] = {
	/* name       mfact nmaster scale layout       rotate/reflect              x     y    resx  resy  rate      mode adaptive*/
	{ "DP-1",     0.5f, 1,      1,    &layouts[3], WL_OUTPUT_TRANSFORM_NORMAL, 0,    439, 1920, 1080, 165.0f,   -1,  0 },
	{ "DP-2",     0.5f, 1,      1,    &layouts[4], WL_OUTPUT_TRANSFORM_270,    1920, 0,   1920, 1080, 144.0f,   -1,  0 },
	{ "DP-3",     0.5f, 1,      1,    &layouts[3], WL_OUTPUT_TRANSFORM_NORMAL, 3000, 439, 1920, 1080, 144.0f,   -1,  0 },
	{ "HDMI-A-1", 0.5f, 1,      1,    &layouts[3], WL_OUTPUT_TRANSFORM_NORMAL, 0,    439, 1920, 1080, 60.0f,    -1,  0 },
	/* default monitor rule: can be changed but cannot be eliminated; at least one monitor rule must exist */
	{ NULL,       0.5f, 1,      1,    &layouts[3], WL_OUTPUT_TRANSFORM_NORMAL, -1,   -1,  0,    0,    0.0f,     0,   1 },
};

/* mirrors: the output on the left shows exactly what the one on the right
 * shows, natively at its own mode (from monrules above). It isn't a monitor
 * of its own; see mirror.h. HDMI-A-1 goes to the stream. */
static const MirrorRule mirrorrules[] = {
	/* output      source */
	{ "HDMI-A-1",  "DP-1" },
};
/* games, by app_id (globs, like in rules): while one is on screen on a
 * mirrored monitor, the mirror only shows the game's own cursor. Steam, Heroic and Lutris
 * games through Proton are all steam_app_*. */
static const char *const mirrorgames[] = { "steam_app_*", "*.exe", "gamescope" };

/* keyboard */
static const struct xkb_rule_names xkb_rules = {
	/* can specify fields: rules, model, layout, variant, options */
	.layout = "us",
	.options = NULL,
};

static const int repeat_rate = 25;
static const int repeat_delay = 600;

/* Trackpad */
static const int tap_to_click = 1;
static const int tap_and_drag = 1;
static const int drag_lock = 1;
static const int natural_scrolling = 0;
static const int disable_while_typing = 1;
static const int left_handed = 0;
static const int middle_button_emulation = 0;
/* You can choose between:
LIBINPUT_CONFIG_SCROLL_NO_SCROLL
LIBINPUT_CONFIG_SCROLL_2FG
LIBINPUT_CONFIG_SCROLL_EDGE
LIBINPUT_CONFIG_SCROLL_ON_BUTTON_DOWN
*/
static const enum libinput_config_scroll_method scroll_method = LIBINPUT_CONFIG_SCROLL_2FG;

/* You can choose between:
LIBINPUT_CONFIG_CLICK_METHOD_NONE
LIBINPUT_CONFIG_CLICK_METHOD_BUTTON_AREAS
LIBINPUT_CONFIG_CLICK_METHOD_CLICKFINGER
*/
static const enum libinput_config_click_method click_method = LIBINPUT_CONFIG_CLICK_METHOD_BUTTON_AREAS;

/* You can choose between:
LIBINPUT_CONFIG_SEND_EVENTS_ENABLED
LIBINPUT_CONFIG_SEND_EVENTS_DISABLED
LIBINPUT_CONFIG_SEND_EVENTS_DISABLED_ON_EXTERNAL_MOUSE
*/
static const uint32_t send_events_mode = LIBINPUT_CONFIG_SEND_EVENTS_ENABLED;

/* You can choose between:
LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT
LIBINPUT_CONFIG_ACCEL_PROFILE_ADAPTIVE
*/
static const enum libinput_config_accel_profile accel_profile = LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT;
static const double accel_speed = 0.0;

/* You can choose between:
LIBINPUT_CONFIG_TAP_MAP_LRM -- 1/2/3 finger tap maps to left/right/middle
LIBINPUT_CONFIG_TAP_MAP_LMR -- 1/2/3 finger tap maps to left/middle/right
*/
static const enum libinput_config_tap_button_map button_map = LIBINPUT_CONFIG_TAP_MAP_LRM;

/* Super, like dwm */
#define MODKEY WLR_MODIFIER_LOGO

#define TAGKEYS(KEY,TAG) \
	{ MODKEY,                    KEY,            view,            {.ui = 1 << TAG} }, \
	{ MODKEY|WLR_MODIFIER_CTRL,  KEY,            toggleview,      {.ui = 1 << TAG} }, \
	{ MODKEY|WLR_MODIFIER_SHIFT, KEY,            tag,             {.ui = 1 << TAG} }, \
	{ MODKEY|WLR_MODIFIER_CTRL|WLR_MODIFIER_SHIFT,KEY,toggletag,  {.ui = 1 << TAG} }

/* helper for spawning shell commands in the pre dwm-5.0 fashion */
#define SHCMD(cmd) { .v = (const char*[]){ "/bin/sh", "-c", cmd, NULL } }

/* commands */
static const char *termcmd[] = { "alacritty", NULL };
static const char *menucmd[] = { "rofi", "-show", "drun", "-show-icons", NULL };

/* dwl matches a key by its plain or its shifted symbol, so Shift+j can be
 * written with XKB_KEY_j. */
static const Key keys[] = {
	/* modifier                  key                  function          argument */
	/* Apps and menus */
	{ MODKEY,                    XKB_KEY_Return,      spawn,            {.v = termcmd} },
	{ MODKEY,                    XKB_KEY_space,       spawn,            {.v = menucmd} },
	{ MODKEY,                    XKB_KEY_r,           spawn,            SHCMD("rofi -show run") },
	{ MODKEY,                    XKB_KEY_e,           spawn,            SHCMD("thunar") },
	{ MODKEY,                    XKB_KEY_m,           spawn,            SHCMD("power-menu") },
	{ MODKEY,                    XKB_KEY_w,           spawn,            SHCMD("awesome-wallpaper-picker") }, /* pick a wallpaper (and colors) */
	{ MODKEY,                    XKB_KEY_n,           spawn,            SHCMD("swaync-client -t -sw") }, /* notification panel */
	{ MODKEY,                    XKB_KEY_c,           spawn,            SHCMD("cliphist list | rofi -dmenu -i -p Clipboard | cliphist decode | wl-copy") }, /* clipboard history */
	{ MODKEY,                    XKB_KEY_l,           spawn,            SHCMD("dwl-lock") }, /* hyprlock; screens off after a minute */
	{ 0,                         XKB_KEY_Print,       spawn,            SHCMD("screenshot-region") },
	/* Media keys */
	{ 0, XKB_KEY_XF86AudioRaiseVolume,  spawn, SHCMD("swayosd-client --output-volume +5 --max-volume 100") },
	{ 0, XKB_KEY_XF86AudioLowerVolume,  spawn, SHCMD("swayosd-client --output-volume -5") },
	{ 0, XKB_KEY_XF86AudioMute,         spawn, SHCMD("swayosd-client --output-volume mute-toggle") },
	{ 0, XKB_KEY_XF86AudioMicMute,      spawn, SHCMD("swayosd-client --input-volume mute-toggle") },
	{ 0, XKB_KEY_XF86AudioPlay,         spawn, SHCMD("playerctl play-pause") },
	{ 0, XKB_KEY_XF86AudioPause,        spawn, SHCMD("playerctl play-pause") },
	{ 0, XKB_KEY_XF86AudioNext,         spawn, SHCMD("playerctl next") },
	{ 0, XKB_KEY_XF86AudioPrev,         spawn, SHCMD("playerctl previous") },
	/* Windows */
	{ MODKEY,                    XKB_KEY_Left,        focusdir,         {.ui = 0} },
	{ MODKEY,                    XKB_KEY_Right,       focusdir,         {.ui = 1} },
	{ MODKEY,                    XKB_KEY_Up,          focusdir,         {.ui = 2} },
	{ MODKEY,                    XKB_KEY_Down,        focusdir,         {.ui = 3} },
	{ MODKEY,                    XKB_KEY_j,           focusstack,       {.i = +1} },
	{ MODKEY,                    XKB_KEY_k,           focusstack,       {.i = -1} },
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_j,           movestack,        {.i = +1} },
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_k,           movestack,        {.i = -1} },
	{ MODKEY|WLR_MODIFIER_CTRL,  XKB_KEY_Return,      zoom,             {0} },
	{ MODKEY,                    XKB_KEY_q,           killclient,       {0} },
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_c,           killclient,       {0} },
	{ MODKEY,                    XKB_KEY_f,           togglefullscreen, {0} },
	{ MODKEY,                    XKB_KEY_v,           togglefloating,   {0} },
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_m,           setlayout,        {.v = &layouts[2]} }, /* max: the closest to dwm's maximize */
	{ MODKEY,                    XKB_KEY_F5,          togglefullscreenadaptivesync, {0} },
	{ MODKEY,                    XKB_KEY_F6,          togglemirrorscanout, {0} }, /* HDMI mirror: direct scanout lock off/on (test) */
	/* Scratchpads */
	{ MODKEY,                    XKB_KEY_s,           togglescratchpad, {0} },
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_s,           addscratchpad,    {0} },
	{ MODKEY|WLR_MODIFIER_CTRL,  XKB_KEY_s,           removescratchpad, {0} },
	/* Tags and monitors */
	{ MODKEY,                    XKB_KEY_Tab,         view,             {0} },
	{ MODKEY,                    XKB_KEY_Escape,      view,             {0} },
	{ MODKEY,                    XKB_KEY_0,           view,             {.ui = ~0} },
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_0,           tag,              {.ui = ~0} },
	{ MODKEY|WLR_MODIFIER_ALT,   XKB_KEY_Right,       focusmon,         {.i = WLR_DIRECTION_RIGHT} },
	{ MODKEY|WLR_MODIFIER_ALT,   XKB_KEY_Left,        focusmon,         {.i = WLR_DIRECTION_LEFT} },
	{ MODKEY|WLR_MODIFIER_CTRL,  XKB_KEY_j,           focusmon,         {.i = WLR_DIRECTION_RIGHT} },
	{ MODKEY|WLR_MODIFIER_CTRL,  XKB_KEY_k,           focusmon,         {.i = WLR_DIRECTION_LEFT} },
	{ MODKEY,                    XKB_KEY_o,           tagmon,           {.i = WLR_DIRECTION_RIGHT} },
	/* Layout */
	{ MODKEY|WLR_MODIFIER_CTRL,  XKB_KEY_space,       setlayout,        {0} }, /* back to the previous layout */
	{ MODKEY|WLR_MODIFIER_ALT,   XKB_KEY_t,           setlayout,        {.v = &layouts[0]} },
	{ MODKEY|WLR_MODIFIER_ALT,   XKB_KEY_f,           setlayout,        {.v = &layouts[1]} },
	{ MODKEY|WLR_MODIFIER_ALT,   XKB_KEY_d,           setlayout,        {.v = &layouts[3]} },
	{ MODKEY|WLR_MODIFIER_ALT,   XKB_KEY_r,           setlayout,        {.v = &layouts[4]} },
	{ MODKEY|WLR_MODIFIER_ALT,   XKB_KEY_l,           setmfact,         {.f = +0.05f} },
	{ MODKEY|WLR_MODIFIER_ALT,   XKB_KEY_h,           setmfact,         {.f = -0.05f} },
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_h,           incnmaster,       {.i = +1} },
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_l,           incnmaster,       {.i = -1} },
	{ MODKEY,                    XKB_KEY_b,           togglebar,        {0} },
	{ MODKEY,                    XKB_KEY_g,           togglegaps,       {0} },
	/* Tags */
	TAGKEYS(                     XKB_KEY_1,           0),
	TAGKEYS(                     XKB_KEY_2,           1),
	TAGKEYS(                     XKB_KEY_3,           2),
	TAGKEYS(                     XKB_KEY_4,           3),
	TAGKEYS(                     XKB_KEY_5,           4),
	TAGKEYS(                     XKB_KEY_6,           5),
	TAGKEYS(                     XKB_KEY_7,           6),
	TAGKEYS(                     XKB_KEY_8,           7),
	TAGKEYS(                     XKB_KEY_9,           8),
	/* dwl */
	{ MODKEY|WLR_MODIFIER_SHIFT, XKB_KEY_q,           quit,             {0} }, /* log out */

	/* Ctrl-Alt-Backspace and Ctrl-Alt-Fx used to be handled by X server */
	{ WLR_MODIFIER_CTRL|WLR_MODIFIER_ALT,XKB_KEY_BackSpace, quit, {0} },
	/* Ctrl-Alt-Fx is used to switch to another VT, if you don't know what a VT is
	 * do not remove them.
	 */
#define CHVT(n) { WLR_MODIFIER_CTRL|WLR_MODIFIER_ALT,XKB_KEY_F##n, chvt, {.ui = (n)} }
	CHVT(1), CHVT(2), CHVT(3), CHVT(4), CHVT(5), CHVT(6),
	CHVT(7), CHVT(8), CHVT(9), CHVT(10), CHVT(11), CHVT(12),
};

static const Button buttons[] = {
	{ MODKEY, BTN_LEFT,   movetile,       {.ui = CurMove} }, /* tiled windows drop into a new spot (mine.h) */
	{ MODKEY, BTN_MIDDLE, togglefloating, {0} },
	{ MODKEY, BTN_RIGHT,  moveresize,     {.ui = CurResize} },
};

static const Axis axes[] = {
	{ MODKEY, AxisUp,   spawn, SHCMD("swayosd-client --output-volume +5 --max-volume 100") },
	{ MODKEY, AxisDown, spawn, SHCMD("swayosd-client --output-volume -5") },
};
