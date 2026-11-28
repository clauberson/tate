#define _POSIX_C_SOURCE 200809L
#include "game.h"

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <X11/keysym.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <time.h>

enum {
    INITIAL_SCALE = 2,
    KEY_COUNT = 256,
    FRAMES_PER_SECOND = 60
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
    XShmSegmentInfo shm;
    int width, height;
    bool detectable_repeat;
    bool mapped, destroyed;
    bool shm_available, shm_attached;
} Video;

typedef struct {
    KeySym down[KEY_COUNT];
    bool jump_pressed, boost_pressed, use_pressed;
} Keyboard;

static void image_destroy(Video *video)
{
    if (!video->image)
        return;
    if (video->shm_attached) {
        XShmDetach(video->display, &video->shm);
        video->image->data = NULL;
        XDestroyImage(video->image);
        shmdt(video->shm.shmaddr);
        video->shm_attached = false;
    } else {
        XDestroyImage(video->image);
    }
    video->image = NULL;
}

static bool shm_error;

static int catch_shm_error(Display *display, XErrorEvent *event)
{
    (void)display;
    (void)event;
    shm_error = true;
    return 0;
}

/* Shared memory spares copying every frame through the X socket. Remote
   displays refuse it, and the caller then falls back to XPutImage. */
static XImage *image_create_shared(Video *video, unsigned w, unsigned h)
{
    XShmSegmentInfo *shm = &video->shm;
    XImage *image = XShmCreateImage(video->display, video->visual, (unsigned)video->depth,
                                    ZPixmap, NULL, shm, w, h);
    if (!image)
        return NULL;
    shm->shmid = shmget(IPC_PRIVATE, (size_t)image->bytes_per_line * h, IPC_CREAT | 0600);
    shm->shmaddr = shm->shmid < 0 ? (char *)-1 : shmat(shm->shmid, NULL, 0);
    if (shm->shmaddr == (char *)-1) {
        if (shm->shmid >= 0)
            shmctl(shm->shmid, IPC_RMID, NULL);
        XDestroyImage(image);
        return NULL;
    }
    image->data = shm->shmaddr;
    shm->readOnly = False;

    shm_error = false;
    const XErrorHandler previous = XSetErrorHandler(catch_shm_error);
    const Status attached = XShmAttach(video->display, shm);
    XSync(video->display, False);
    XSetErrorHandler(previous);
    shmctl(shm->shmid, IPC_RMID, NULL);
    if (!attached || shm_error) {
        image->data = NULL;
        XDestroyImage(image);
        shmdt(shm->shmaddr);
        return NULL;
    }
    video->shm_attached = true;
    return image;
}

static bool image_resize(Video *video, int w, int h)
{
    image_destroy(video);
    if (video->shm_available)
        video->image = image_create_shared(video, (unsigned)w, (unsigned)h);
    if (!video->image) {
        video->shm_available = false;
        video->image = XCreateImage(video->display, video->visual, (unsigned)video->depth,
                                    ZPixmap, 0, NULL, (unsigned)w, (unsigned)h, 32, 0);
        if (!video->image)
            return false;
        video->image->data = calloc((size_t)h, (size_t)video->image->bytes_per_line);
        if (!video->image->data)
            return false;
    }
    XClearWindow(video->display, video->window);
    return true;
}

static void video_close(Video *video)
{
    image_destroy(video);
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
    video->shm_available = XShmQueryExtension(display);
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
    /* Whole multiples keep every game pixel the same size. A window smaller
       than the game shrinks it, keeping the proportion. */
    const int scale = video->width / VIEW_WIDTH < video->height / VIEW_HEIGHT
        ? video->width / VIEW_WIDTH : video->height / VIEW_HEIGHT;
    int w = VIEW_WIDTH * scale;
    int h = VIEW_HEIGHT * scale;
    if (scale < 1) {
        w = video->width;
        h = video->height;
        if (w * VIEW_HEIGHT > h * VIEW_WIDTH)
            w = h * VIEW_WIDTH / VIEW_HEIGHT;
        else
            h = w * VIEW_HEIGHT / VIEW_WIDTH;
    }
    if (w <= 0 || h <= 0)
        return true;
    if ((!video->image || video->image->width != w || video->image->height != h) &&
        !image_resize(video, w, h))
        return false;

    XImage *image = video->image;
    const size_t stride = (size_t)image->bytes_per_line;
    const uint32_t byte_order_probe = 1;
    const bool little_endian = *(const unsigned char *)&byte_order_probe == 1;
    const bool direct = image->bits_per_pixel == 32 && image->red_mask == 0xff0000 &&
        image->green_mask == 0xff00 && image->blue_mask == 0xff &&
        ((image->byte_order == LSBFirst) == little_endian);
    if (direct && scale >= 1) {
        for (int y = 0; y < VIEW_HEIGHT; ++y) {
            char *first = image->data + (size_t)(y * scale) * stride;
            uint32_t *dest = (uint32_t *)first;
            const uint32_t *row = pixels + y * VIEW_WIDTH;
            for (int x = 0; x < VIEW_WIDTH; ++x)
                for (int k = 0; k < scale; ++k)
                    *dest++ = row[x];
            for (int k = 1; k < scale; ++k)
                memcpy(first + (size_t)k * stride, first, (size_t)w * sizeof *pixels);
        }
    } else {
        for (int y = 0; y < h; ++y) {
            const uint32_t *row = pixels + (y * VIEW_HEIGHT / h) * VIEW_WIDTH;
            uint32_t *dest = (uint32_t *)(image->data + (size_t)y * stride);
            for (int x = 0; x < w; ++x) {
                const uint32_t color = row[x * VIEW_WIDTH / w];
                if (direct)
                    dest[x] = color;
                else
                    XPutPixel(image, x, y, visual_pixel(image, color));
            }
        }
    }

    const int left = (video->width - w) / 2;
    const int top = (video->height - h) / 2;
    if (video->shm_attached) {
        XShmPutImage(video->display, video->window, video->gc, image, 0, 0, left, top,
                     (unsigned)w, (unsigned)h, False);
        /* The server reads the shared buffer later; wait before drawing over it. */
        XSync(video->display, False);
    } else {
        XPutImage(video->display, video->window, video->gc, image, 0, 0, left, top,
                  (unsigned)w, (unsigned)h);
        XFlush(video->display);
    }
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
        input.restart_held |= key == XK_r;
    }
    clear_actions(keyboard);
    return input;
}

/* While playing, R only restarts when held (see game_step), so a slip from E
   does not throw the current level away. In the menus it acts at once. */
static void press(Game *game, Keyboard *keyboard, KeySym key)
{
    const bool enter = key == XK_Return || key == XK_KP_Enter;
    if (game->mode == PLAYING) {
        if (key == XK_p) {
            game->mode = PAUSED;
            clear_actions(keyboard);
            return;
        }
        keyboard->jump_pressed |= is_jump(key);
        keyboard->boost_pressed |= is_boost(key);
        keyboard->use_pressed |= key == XK_e;
    } else if (key == XK_r && (game->mode == PAUSED || game->mode == LEVEL_CLEARED)) {
        game_restart(game);
        clear_actions(keyboard);
    } else if (game->mode == PAUSED && (key == XK_p || enter)) {
        game->mode = PLAYING;
    } else if (game->mode == LEVEL_CLEARED && enter) {
        game_advance(game);
        clear_actions(keyboard);
    } else if ((game->mode == TITLE || game->mode == COMPLETE) && (enter || key == XK_r)) {
        game_new_run(game);
        clear_actions(keyboard);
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
            if (key == XK_Escape) {
                if (game->mode != PLAYING)
                    return false;
                game->mode = PAUSED;
                clear_actions(keyboard);
            } else if (key == XK_F11) {
                video_toggle_fullscreen(video);
            } else {
                press(game, keyboard, key);
            }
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

/* The best time lives in $XDG_DATA_HOME/tate/recorde-campanha (by default under
   ~/.local/share), as milliseconds on a single line. */
static bool record_path(char *path, size_t size, bool create)
{
    const char *data = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int length = -1;
    if (data && data[0] == '/')
        length = snprintf(path, size, "%s/tate/recorde-campanha", data);
    else if (home && home[0] == '/')
        length = snprintf(path, size, "%s/.local/share/tate/recorde-campanha", home);
    if (length < 0 || (size_t)length >= size)
        return false;
    for (char *slash = strchr(path + 1, '/'); create && slash; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        struct stat info;
        const bool ready = mkdir(path, 0755) == 0 ||
            (stat(path, &info) == 0 && S_ISDIR(info.st_mode));
        *slash = '/';
        if (!ready)
            return false;
    }
    return true;
}

static unsigned record_load(void)
{
    char path[4096];
    FILE *file = record_path(path, sizeof path, false) ? fopen(path, "r") : NULL;
    if (!file)
        return 0;
    unsigned long milliseconds = 0;
    const bool valid = fscanf(file, "%lu", &milliseconds) == 1;
    fclose(file);
    if (!valid || milliseconds == 0 || milliseconds > 360000000ul)
        return 0;
    return (unsigned)((milliseconds * STEPS_PER_SECOND + 500) / 1000);
}

static void record_save(unsigned ticks)
{
    char path[4096], temporary[4100];
    if (!record_path(path, sizeof path, true)) {
        fputs("TATE: nao foi possivel criar a pasta do recorde.\n", stderr);
        return;
    }
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    FILE *file = fopen(temporary, "w");
    const unsigned long milliseconds = ticks * 1000ul / STEPS_PER_SECOND;
    const bool written = file && fprintf(file, "%lu\n", milliseconds) > 0;
    if ((file && fclose(file) != 0) || !written || rename(temporary, path) != 0) {
        remove(temporary);
        fputs("TATE: nao foi possivel salvar o recorde.\n", stderr);
    }
}

/* Sleeps until the next frame time rather than for a fixed pause, so the
   frame rate does not drift with the cost of drawing. */
static void wait_for_frame(struct timespec *deadline)
{
    deadline->tv_nsec += 1000000000L / FRAMES_PER_SECOND;
    if (deadline->tv_nsec >= 1000000000L) {
        deadline->tv_nsec -= 1000000000L;
        ++deadline->tv_sec;
    }
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (now.tv_sec > deadline->tv_sec ||
        (now.tv_sec == deadline->tv_sec && now.tv_nsec > deadline->tv_nsec))
        *deadline = now;
    while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, deadline, NULL) == EINTR)
        continue;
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
    game.best_ticks = record_load();
    Keyboard keyboard = {0};
    double previous = seconds();
    double elapsed = 0;
    int status = EXIT_SUCCESS;
    bool dirty = true;
    struct timespec deadline;
    clock_gettime(CLOCK_MONOTONIC, &deadline);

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
        if (game.mode == COMPLETE && previous_mode != COMPLETE && game.new_record)
            record_save(game.best_ticks);

        dirty |= previous_mode != game.mode;
        if (video.mapped && (dirty || game.mode == PLAYING)) {
            const float alpha = game.mode == PLAYING ? (float)(elapsed / STEP_SECONDS) : 1;
            draw_game(frame, &game, alpha);
            if (!video_draw(&video, frame)) {
                fputs("TATE: memoria insuficiente para desenhar a janela.\n", stderr);
                status = EXIT_FAILURE;
                break;
            }
            dirty = false;
        }
        wait_for_frame(&deadline);
    }
    video_close(&video);
    return status;
}
