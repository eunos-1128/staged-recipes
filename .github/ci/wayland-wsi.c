/* CI-only check of ANGLE's actual Wayland/Vulkan window surface using Lavapipe. */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <EGL/eglext_angle.h>
#include <GLES2/gl2.h>
#include <wayland-client.h>
#include <wayland-egl.h>
#include "xdg-shell-client-protocol.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct state {
    struct wl_compositor *compositor;
    struct xdg_wm_base *shell;
    int configured, closed, frame_done;
    int width, height;
};

static void ping(void *data, struct xdg_wm_base *shell, uint32_t serial)
{
    (void)data;
    xdg_wm_base_pong(shell, serial);
}
static const struct xdg_wm_base_listener shell_listener = { .ping = ping };

static void global(void *data, struct wl_registry *reg, uint32_t name,
                   const char *interface, uint32_t version)
{
    (void)version;
    struct state *s = data;
    if (!strcmp(interface, wl_compositor_interface.name))
        s->compositor = wl_registry_bind(reg, name, &wl_compositor_interface, 1);
    if (!strcmp(interface, xdg_wm_base_interface.name)) {
        s->shell = wl_registry_bind(reg, name, &xdg_wm_base_interface, 1);
        xdg_wm_base_add_listener(s->shell, &shell_listener, s);
    }
}
static void global_remove(void *data, struct wl_registry *reg, uint32_t name)
{
    (void)data; (void)reg; (void)name;
}
static const struct wl_registry_listener registry_listener = {
    .global = global, .global_remove = global_remove
};

static void configured(void *data, struct xdg_surface *surface, uint32_t serial)
{
    struct state *s = data;
    xdg_surface_ack_configure(surface, serial);
    s->configured = 1;
}
static const struct xdg_surface_listener surface_listener = { .configure = configured };

static void configure_toplevel(void *data, struct xdg_toplevel *toplevel,
                               int32_t width, int32_t height, struct wl_array *states)
{
    (void)toplevel; (void)states;
    struct state *s = data;
    if (width > 0) s->width = width;
    if (height > 0) s->height = height;
}
static void close_toplevel(void *data, struct xdg_toplevel *toplevel)
{
    (void)toplevel;
    ((struct state *)data)->closed = 1;
}
static const struct xdg_toplevel_listener toplevel_listener = {
    .configure = configure_toplevel, .close = close_toplevel
};

static void frame_done(void *data, struct wl_callback *cb, uint32_t time)
{
    (void)time;
    ((struct state *)data)->frame_done = 1;
    wl_callback_destroy(cb);
}
static const struct wl_callback_listener frame_listener = { .done = frame_done };

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "Check failed: %s (line %d)\n", #condition, __LINE__); return 1; \
} } while (0)
#define CHECK_EGL(condition) do { if (!(condition)) { \
    fprintf(stderr, "EGL failed: %s (0x%x, line %d)\n", #condition, eglGetError(), __LINE__); return 1; \
} } while (0)

int main(void)
{
    struct state s = { .width = 128, .height = 128 };
    struct wl_display *display = wl_display_connect(NULL);
    CHECK(display);
    struct wl_registry *registry = wl_display_get_registry(display);
    CHECK(registry);
    CHECK(wl_registry_add_listener(registry, &registry_listener, &s) == 0);
    CHECK(wl_display_roundtrip(display) >= 0);
    CHECK(s.compositor && s.shell);

    struct wl_surface *surface = wl_compositor_create_surface(s.compositor);
    CHECK(surface);
    struct xdg_surface *xdg = xdg_wm_base_get_xdg_surface(s.shell, surface);
    CHECK(xdg);
    CHECK(xdg_surface_add_listener(xdg, &surface_listener, &s) == 0);
    struct xdg_toplevel *toplevel = xdg_surface_get_toplevel(xdg);
    CHECK(toplevel);
    CHECK(xdg_toplevel_add_listener(toplevel, &toplevel_listener, &s) == 0);
    xdg_toplevel_set_title(toplevel, "ANGLE Wayland Vulkan CI");
    wl_surface_commit(surface);
    while (!s.configured && !s.closed)
        CHECK(wl_display_dispatch(display) >= 0);
    CHECK(s.configured && !s.closed);
    struct wl_egl_window *window = wl_egl_window_create(surface, s.width, s.height);
    CHECK(window);
    puts("Wayland xdg-shell window configured");

    const EGLAttrib display_attrs[] = {
        EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE,
        EGL_PLATFORM_ANGLE_NATIVE_PLATFORM_TYPE_ANGLE, EGL_PLATFORM_WAYLAND_EXT,
        EGL_NONE
    };
    EGLDisplay egl = eglGetPlatformDisplay(EGL_PLATFORM_ANGLE_ANGLE, display, display_attrs);
    EGLint major, minor;
    CHECK_EGL(egl != EGL_NO_DISPLAY && eglInitialize(egl, &major, &minor));
    CHECK_EGL(eglBindAPI(EGL_OPENGL_ES_API));
    const EGLint config_attrs[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE
    };
    const EGLint context_attrs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLConfig config;
    EGLint count;
    CHECK_EGL(eglChooseConfig(egl, config_attrs, &config, 1, &count) && count > 0);
    EGLSurface win = eglCreateWindowSurface(egl, config, (EGLNativeWindowType)(uintptr_t)window, NULL);
    CHECK_EGL(win != EGL_NO_SURFACE);
    EGLContext context = eglCreateContext(egl, config, EGL_NO_CONTEXT, context_attrs);
    CHECK_EGL(context != EGL_NO_CONTEXT);
    CHECK_EGL(eglMakeCurrent(egl, win, win, context));
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    CHECK(renderer && strstr(renderer, "Vulkan") && strstr(renderer, "llvmpipe"));
    printf("ANGLE Wayland renderer: %s\n", renderer);
    glClearColor(1, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    unsigned char pixel[4] = {0};
    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    CHECK(glGetError() == GL_NO_ERROR && pixel[0] == 255 && !pixel[1] && !pixel[2]);
    printf("ANGLE Wayland pixel: %u %u %u %u\n", pixel[0], pixel[1], pixel[2], pixel[3]);

    struct wl_callback *frame = wl_surface_frame(surface);
    CHECK(frame && wl_callback_add_listener(frame, &frame_listener, &s) == 0);
    CHECK_EGL(eglSwapBuffers(egl, win));
    puts("ANGLE Wayland eglSwapBuffers passed");
    while (!s.frame_done && !s.closed)
        CHECK(wl_display_dispatch(display) >= 0);
    CHECK(s.frame_done && wl_display_get_error(display) == 0);
    puts("Weston acknowledged the presented frame");

    CHECK_EGL(eglMakeCurrent(egl, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
    CHECK_EGL(eglDestroyContext(egl, context));
    CHECK_EGL(eglDestroySurface(egl, win));
    CHECK_EGL(eglTerminate(egl));
    wl_egl_window_destroy(window);
    xdg_toplevel_destroy(toplevel);
    xdg_surface_destroy(xdg);
    wl_surface_destroy(surface);
    xdg_wm_base_destroy(s.shell);
    wl_compositor_destroy(s.compositor);
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return 0;
}
