#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <EGL/eglext_angle.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <GLES2/gl2ext_angle.h>
#include <GLES3/gl3.h>
#include <string.h>
int main(void) {
    const char *extensions = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    if (!extensions || !strstr(extensions, "EGL_ANGLE_platform_angle") ||
        !eglGetProcAddress("glGetString")) return 1;
#ifdef _WIN32
    if (!strstr(extensions, "EGL_ANGLE_platform_angle_d3d") ||
        !strstr(extensions, "EGL_ANGLE_platform_angle_opengl")) return 2;
#endif
#ifdef __APPLE__
    if (!strstr(extensions, "EGL_ANGLE_platform_angle_metal") ||
        !strstr(extensions, "EGL_ANGLE_platform_angle_opengl")) return 3;
#endif
    (void)glGetError();
    return 0;
}
