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
int main(void) {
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
    if (getenv("ANGLE_VALIDATE_GRAPHICS")) {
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
    }
#endif
    (void)glGetError();
    return 0;
}
