#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <EGL/eglext_angle.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <GLES2/gl2ext_angle.h>
#include <GLES3/gl3.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    const char *extensions = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    if (!extensions || !strstr(extensions, "EGL_ANGLE_platform_angle") ||
        !eglGetProcAddress("glGetString")) return 1;
#ifdef _WIN32
    if (!strstr(extensions, "EGL_ANGLE_platform_angle_d3d") ||
        !strstr(extensions, "EGL_ANGLE_platform_angle_opengl")) return 2;
#endif
#ifdef __linux__
    if (!strstr(extensions, "EGL_KHR_platform_gbm") ||
        !strstr(extensions, "EGL_ANGLE_platform_angle_device_type_egl_angle") ||
        !strstr(extensions, "EGL_ANGLE_x11_visual")) return 3;
    puts("GBM, X11 and EGL device platform extensions enabled");
    if (!strstr(extensions, "EGL_ANGLE_platform_angle_vulkan") ||
        !strstr(extensions, "EGL_EXT_platform_wayland")) return 7;
    if (argc > 1 && !strcmp(argv[1], "--vulkan")) {
        EGLint major, minor;
        const EGLAttrib vk_attrs[] = {
            EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_VULKAN_ANGLE,
            EGL_PLATFORM_ANGLE_NATIVE_PLATFORM_TYPE_ANGLE, EGL_PLATFORM_SURFACELESS_MESA, EGL_NONE
        };
        EGLDisplay vk_display = eglGetPlatformDisplay(EGL_PLATFORM_ANGLE_ANGLE, EGL_DEFAULT_DISPLAY, vk_attrs);
        if (vk_display == EGL_NO_DISPLAY || !eglInitialize(vk_display, &major, &minor)) {
            fprintf(stderr, "ANGLE Vulkan EGL initialization failed: 0x%x\n", eglGetError());
            return 8;
        }
        const EGLint config_attrs[] = {
            EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE
        };
        const EGLint pbuffer_attrs[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
        const EGLint context_attrs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
        EGLConfig config;
        EGLint num_configs;
        if (!eglBindAPI(EGL_OPENGL_ES_API) ||
            !eglChooseConfig(vk_display, config_attrs, &config, 1, &num_configs) || !num_configs) return 9;
        EGLSurface surface = eglCreatePbufferSurface(vk_display, config, pbuffer_attrs);
        EGLContext context = eglCreateContext(vk_display, config, EGL_NO_CONTEXT, context_attrs);
        if (surface == EGL_NO_SURFACE || context == EGL_NO_CONTEXT ||
            !eglMakeCurrent(vk_display, surface, surface, context)) return 10;
        const char *renderer = (const char *)glGetString(GL_RENDERER);
        if (!renderer || !strstr(renderer, "Vulkan") || !strstr(renderer, "llvmpipe")) return 11;
        printf("ANGLE Vulkan renderer: %s\n", renderer);
        unsigned char pixel[4] = {0};
        glClearColor(1.0, 0.0, 0.0, 1.0);
        glClear(GL_COLOR_BUFFER_BIT);
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        if (glGetError() != GL_NO_ERROR || pixel[0] != 255 || pixel[1] || pixel[2] || pixel[3] != 255)
            return 12;
        eglMakeCurrent(vk_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroyContext(vk_display, context);
        eglDestroySurface(vk_display, surface);
        eglTerminate(vk_display);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--gl")) {
        const EGLAttrib attrs[] = {
            EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_OPENGL_ANGLE,
            EGL_PLATFORM_ANGLE_NATIVE_PLATFORM_TYPE_ANGLE, EGL_PLATFORM_SURFACELESS_MESA, EGL_NONE
        };
        EGLDisplay display = eglGetPlatformDisplay(EGL_PLATFORM_ANGLE_ANGLE, EGL_DEFAULT_DISPLAY, attrs);
        EGLint major, minor;
        if (display == EGL_NO_DISPLAY || !eglInitialize(display, &major, &minor)) {
            fprintf(stderr, "ANGLE EGL initialization failed: 0x%x\n", eglGetError());
            return 4;
        }
        const char *display_extensions = eglQueryString(display, EGL_EXTENSIONS);
        printf("ANGLE EGL %d.%d; %s\n", major, minor, eglQueryString(display, EGL_VENDOR));
        if (display_extensions && strstr(display_extensions, "EGL_EXT_image_dma_buf_import_modifiers")) {
            PFNEGLQUERYDMABUFFORMATSEXTPROC query = (PFNEGLQUERYDMABUFFORMATSEXTPROC)eglGetProcAddress("eglQueryDmaBufFormatsEXT");
            EGLint count = 0;
            if (!query || !query(display, 0, NULL, &count)) return 5;
            printf("DMA-BUF import formats: %d\n", count);
        } else {
            puts("DMA-BUF modifiers unavailable on this EGL driver; real GPU import not tested");
        }
        eglTerminate(display);
        if (getenv("DISPLAY")) {
            const EGLAttrib x11_attrs[] = {
                EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_OPENGL_ANGLE,
                EGL_PLATFORM_ANGLE_NATIVE_PLATFORM_TYPE_ANGLE, EGL_PLATFORM_X11_EXT, EGL_NONE
            };
            EGLDisplay x11_display = eglGetPlatformDisplay(EGL_PLATFORM_ANGLE_ANGLE, EGL_DEFAULT_DISPLAY, x11_attrs);
            if (x11_display == EGL_NO_DISPLAY || !eglInitialize(x11_display, &major, &minor)) {
                fprintf(stderr, "ANGLE X11 EGL initialization failed: 0x%x\n", eglGetError());
                return 6;
            }
            puts("ANGLE X11 EGL initialization passed");
            eglTerminate(x11_display);
        }
        return 0;
    }
#endif
    (void)glGetError();
    return 0;
}
