#define _POSIX_C_SOURCE 200809L
#include "game.h"

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum {
    INITIAL_SCALE = 2,
    MAX_SCALE = 4,
    KEY_COUNT = 256
};

typedef struct {
    Display *display;
    Window window;
    GC gc;
    Visual *visual;
    int depth;
    Atom wm_protocols, wm_delete;
    Atom net_wm_state, net_wm_fullscreen;
    XImage *image;
    int width, height;
    bool detectable_repeat;
    bool mapped, destroyed;
} Video;

typedef struct {
    KeySym down[KEY_COUNT];
    bool jump_pressed, boost_pressed, use_pressed;
} Keyboard;

static void video_close(Video *video)
{
    if (video->image)
        XDestroyImage(video->image);
    if (video->gc)
        XFreeGC(video->display, video->gc);
    if (video->window && !video->destroyed)
        XDestroyWindow(video->display, video->window);
    XCloseDisplay(video->display);
}

static bool video_open(Video *video)
{
    *video = (Video){.width = VIEW_WIDTH * INITIAL_SCALE,
                     .height = VIEW_HEIGHT * INITIAL_SCALE};
    Display *display = video->display = XOpenDisplay(NULL);
    if (!display) {
        fputs("TATE: nao foi possivel abrir a sessao X11 ou XWayland.\n", stderr);
        return false;
    }

    const int screen = DefaultScreen(display);
    video->visual = DefaultVisual(display, screen);
    video->depth = DefaultDepth(display, screen);
    if (video->visual->class != TrueColor) {
        fputs("TATE: o jogo requer um visual X11 TrueColor.\n", stderr);
        video_close(video);
        return false;
    }

    const Window root = RootWindow(display, screen);
    const unsigned long black = BlackPixel(display, screen);
    video->window = XCreateSimpleWindow(display, root, 0, 0, (unsigned)video->width,
                                        (unsigned)video->height, 0, black, black);
    if (video->window)
        video->gc = XCreateGC(display, video->window, 0, NULL);
    if (!video->window || !video->gc) {
        fputs("TATE: nao foi possivel criar a janela.\n", stderr);
        video_close(video);
        return false;
    }

    XSizeHints hints = {.flags = PMinSize | PSize,
                        .min_width = VIEW_WIDTH, .min_height = VIEW_HEIGHT,
                        .width = video->width, .height = video->height};
    XSetWMNormalHints(display, video->window, &hints);
    XStoreName(display, video->window, "TATE - Estacao a deriva");
    XClassHint window_class = {.res_name = "tate", .res_class = "Tate"};
    XSetClassHint(display, video->window, &window_class);
    video->wm_protocols = XInternAtom(display, "WM_PROTOCOLS", False);
    video->wm_delete = XInternAtom(display, "WM_DELETE_WINDOW", False);
    video->net_wm_state = XInternAtom(display, "_NET_WM_STATE", False);
    video->net_wm_fullscreen = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);
    XSetWMProtocols(display, video->window, &video->wm_delete, 1);
    XSelectInput(display, video->window, ExposureMask | StructureNotifyMask |
                 KeyPressMask | KeyReleaseMask | FocusChangeMask);

    Bool can_detect = False;
    XkbSetDetectableAutoRepeat(display, True, &can_detect);
    video->detectable_repeat = can_detect;
    XMapWindow(display, video->window);
    return true;
}

static void video_toggle_fullscreen(const Video *video)
{
    enum { NET_WM_STATE_TOGGLE = 2, NORMAL_APPLICATION = 1 };
    Display *display = video->display;
    XEvent request = {.xclient = {.type = ClientMessage,
                                 .display = display,
                                 .window = video->window,
                                 .message_type = video->net_wm_state,
                                 .format = 32,
                                 .data.l = {NET_WM_STATE_TOGGLE,
                                            (long)video->net_wm_fullscreen,
                                            0, NORMAL_APPLICATION, 0}}};
    XSendEvent(display, DefaultRootWindow(display), False,
               SubstructureRedirectMask | SubstructureNotifyMask, &request);
}

static unsigned long channel(uint32_t component, unsigned long mask)
{
    if (mask == 0)
        return 0;
    unsigned shift = 0;
    while (((mask >> shift) & 1ul) == 0)
        ++shift;
    const uint64_t scaled = component * (uint64_t)(mask >> shift) / 255u;
    return (unsigned long)(scaled << shift) & mask;
}

static unsigned long visual_pixel(const XImage *image, uint32_t rgb)
{
    return channel(rgb >> 16, image->red_mask)
        | channel((rgb >> 8) & 255, image->green_mask)
        | channel(rgb & 255, image->blue_mask);
}

static bool video_draw(Video *video, const uint32_t *pixels)
{
    int w = video->width < VIEW_WIDTH * MAX_SCALE ? video->width : VIEW_WIDTH * MAX_SCALE;
    int h = video->height < VIEW_HEIGHT * MAX_SCALE ? video->height : VIEW_HEIGHT * MAX_SCALE;
    if (w * VIEW_HEIGHT > h * VIEW_WIDTH)
        w = h * VIEW_WIDTH / VIEW_HEIGHT;
    else
        h = w * VIEW_HEIGHT / VIEW_WIDTH;
    if (w <= 0 || h <= 0)
        return true;

    if (!video->image || video->image->width != w || video->image->height != h) {
        if (video->image)
            XDestroyImage(video->image);
        video->image = XCreateImage(video->display, video->visual, (unsigned)video->depth,
                                    ZPixmap, 0, NULL, (unsigned)w, (unsigned)h, 32, 0);
        if (!video->image)
            return false;
        video->image->data = calloc((size_t)h, (size_t)video->image->bytes_per_line);
        if (!video->image->data)
            return false;
        XClearWindow(video->display, video->window);
    }

    XImage *image = video->image;
    const uint32_t byte_order_probe = 1;
    const bool little_endian = *(const unsigned char *)&byte_order_probe == 1;
    const bool direct = image->bits_per_pixel == 32 && image->red_mask == 0xff0000 &&
        image->green_mask == 0xff00 && image->blue_mask == 0xff &&
        ((image->byte_order == LSBFirst) == little_endian);
    int columns[VIEW_WIDTH * MAX_SCALE];
    for (int x = 0; x < w; ++x)
        columns[x] = x * VIEW_WIDTH / w;

    for (int y = 0; y < h; ++y) {
        const uint32_t *row = pixels + (y * VIEW_HEIGHT / h) * VIEW_WIDTH;
        if (direct) {
            uint32_t *dest = (uint32_t *)(image->data + y * image->bytes_per_line);
            for (int x = 0; x < w; ++x)
                dest[x] = row[columns[x]];
        } else {
            for (int x = 0; x < w; ++x)
                XPutPixel(image, x, y, visual_pixel(image, row[columns[x]]));
        }
    }
    XPutImage(video->display, video->window, video->gc, image, 0, 0,
              (video->width - w) / 2, (video->height - h) / 2, (unsigned)w, (unsigned)h);
    XFlush(video->display);
    return true;
}

static bool is_jump(KeySym key)
{
    return key == XK_space || key == XK_Up || key == XK_w;
}

static bool is_boost(KeySym key)
{
    return key == XK_x || key == XK_Shift_L || key == XK_Shift_R;
}

static void clear_actions(Keyboard *keyboard)
{
    keyboard->jump_pressed = false;
    keyboard->boost_pressed = false;
    keyboard->use_pressed = false;
}

static Input input_step(Keyboard *keyboard)
{
    Input input = {.jump_pressed = keyboard->jump_pressed,
                   .boost_pressed = keyboard->boost_pressed,
                   .use_pressed = keyboard->use_pressed};
    for (int i = 0; i < KEY_COUNT; ++i) {
        const KeySym key = keyboard->down[i];
        input.left |= key == XK_Left || key == XK_a;
        input.right |= key == XK_Right || key == XK_d;
        input.jump_held |= is_jump(key);
    }
    clear_actions(keyboard);
    return input;
}

static void press(Game *game, Keyboard *keyboard, KeySym key)
{
    if (key == XK_r || ((key == XK_Return || key == XK_KP_Enter) &&
                        (game->mode == TITLE || game->mode == COMPLETE))) {
        game_start(game);
        clear_actions(keyboard);
    } else if (game->mode == PLAYING && key == XK_p) {
        game->mode = PAUSED;
        clear_actions(keyboard);
    } else if (game->mode == PAUSED &&
               (key == XK_p || key == XK_Return || key == XK_KP_Enter)) {
        game->mode = PLAYING;
    } else if (game->mode == PLAYING) {
        keyboard->jump_pressed |= is_jump(key);
        keyboard->boost_pressed |= is_boost(key);
        keyboard->use_pressed |= key == XK_e;
    }
}

static void cancel_input(Game *game, Keyboard *keyboard)
{
    *keyboard = (Keyboard){0};
    if (game->mode == PLAYING)
        game->mode = PAUSED;
}

static bool handle_events(Video *video, Game *game, Keyboard *keyboard, bool *dirty)
{
    Display *display = video->display;
    while (XPending(display)) {
        XEvent event;
        XNextEvent(display, &event);
        switch (event.type) {
        case MapNotify:
            video->mapped = true;
            *dirty = true;
            break;
        case UnmapNotify:
            video->mapped = false;
            cancel_input(game, keyboard);
            break;
        case Expose:
            *dirty = true;
            break;
        case ConfigureNotify:
            video->width = event.xconfigure.width;
            video->height = event.xconfigure.height;
            XClearWindow(display, video->window);
            *dirty = true;
            break;
        case FocusOut:
            if (event.xfocus.mode == NotifyNormal && event.xfocus.detail != NotifyInferior) {
                cancel_input(game, keyboard);
                *dirty = true;
            }
            break;
        case DestroyNotify:
            video->destroyed = true;
            return false;
        case ClientMessage:
            if (event.xclient.message_type == video->wm_protocols &&
                event.xclient.format == 32 &&
                (Atom)event.xclient.data.l[0] == video->wm_delete)
                return false;
            break;
        case KeyPress: {
            const unsigned index = event.xkey.keycode;
            if (index >= KEY_COUNT || keyboard->down[index])
                break;
            const KeySym key = XLookupKeysym(&event.xkey, 0);
            if (key == XK_Escape)
                return false;
            if (key == XK_F11)
                video_toggle_fullscreen(video);
            else
                press(game, keyboard, key);
            keyboard->down[index] = key;
            *dirty = true;
            break;
        }
        case KeyRelease: {
            const unsigned index = event.xkey.keycode;
            if (!video->detectable_repeat && XEventsQueued(display, QueuedAfterReading)) {
                XEvent next;
                XPeekEvent(display, &next);
                if (next.type == KeyPress && next.xkey.time == event.xkey.time &&
                    next.xkey.keycode == index) {
                    XNextEvent(display, &next);
                    break;
                }
            }
            if (index < KEY_COUNT)
                keyboard->down[index] = NoSymbol;
            break;
        }
        }
    }
    return true;
}

static double seconds(void)
{
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return time.tv_sec + time.tv_nsec / 1000000000.0;
}

int main(void)
{
    Video video;
    if (!video_open(&video))
        return EXIT_FAILURE;

    static uint32_t frame[VIEW_WIDTH * VIEW_HEIGHT];
    Game game;
    game_start(&game);
    game.mode = TITLE;
    Keyboard keyboard = {0};
    double previous = seconds();
    double elapsed = 0;
    int status = EXIT_SUCCESS;
    bool dirty = true;

    while (handle_events(&video, &game, &keyboard, &dirty)) {
        const double now = seconds();
        const double delta = now - previous;
        previous = now;
        elapsed += delta < .1 ? delta : .1;
        const Mode previous_mode = game.mode;
        while (elapsed >= STEP_SECONDS) {
            game_step(&game, input_step(&keyboard));
            elapsed -= STEP_SECONDS;
        }

        dirty |= previous_mode != game.mode;
        if (video.mapped && (dirty || game.mode == PLAYING)) {
            draw_game(frame, &game);
            if (!video_draw(&video, frame)) {
                fputs("TATE: memoria insuficiente para desenhar a janela.\n", stderr);
                status = EXIT_FAILURE;
                break;
            }
            dirty = false;
        }
        const long sleep_ns = game.mode == PLAYING ? 13000000L : 16000000L;
        nanosleep(&(struct timespec){.tv_nsec = sleep_ns}, NULL);
    }
    video_close(&video);
    return status;
}
