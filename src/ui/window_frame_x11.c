#define _GNU_SOURCE
#include "ui/window_frame_native.h"

/* Kept apart from raylib sources: Xlib.h and raylib.h both define Font. */
#include <X11/Xlib.h>
#include <dlfcn.h>

#include <stddef.h>
#include <string.h>

typedef struct GLFWwindow GLFWwindow;
typedef int (*gdox_glfw_get_platform_fn)(void);
typedef GLFWwindow *(*gdox_glfw_get_current_context_fn)(void);
typedef Display *(*gdox_glfw_get_x11_display_fn)(void);
typedef Window (*gdox_glfw_get_x11_window_fn)(GLFWwindow *window);

/* Resolve statically linked GLFW directly (release builds) while staying
 * linkable against shared system libraylib builds that hide GLFW symbols. */
extern int glfwGetPlatform(void) __attribute__((weak));
extern GLFWwindow *glfwGetCurrentContext(void) __attribute__((weak));
extern Display *glfwGetX11Display(void) __attribute__((weak));
extern Window glfwGetX11Window(GLFWwindow *window) __attribute__((weak));

#define GDOX_GLFW_PLATFORM_X11 0x00060004

typedef struct gdox_glfw_x11_api {
    bool resolved;
    gdox_glfw_get_platform_fn get_platform;
    gdox_glfw_get_current_context_fn get_current_context;
    gdox_glfw_get_x11_display_fn get_x11_display;
    gdox_glfw_get_x11_window_fn get_x11_window;
} gdox_glfw_x11_api;

static gdox_glfw_x11_api glfw_x11;

static bool resolve_glfw_x11(void)
{
    if (!glfw_x11.resolved) {
        glfw_x11.resolved = true;
        glfw_x11.get_platform = glfwGetPlatform;
        glfw_x11.get_current_context = glfwGetCurrentContext;
        glfw_x11.get_x11_display = glfwGetX11Display;
        glfw_x11.get_x11_window = glfwGetX11Window;
        if (glfw_x11.get_platform == NULL) {
            *(void **)(&glfw_x11.get_platform) =
                dlsym(RTLD_DEFAULT, "glfwGetPlatform");
        }
        if (glfw_x11.get_current_context == NULL) {
            *(void **)(&glfw_x11.get_current_context) =
                dlsym(RTLD_DEFAULT, "glfwGetCurrentContext");
        }
        if (glfw_x11.get_x11_display == NULL) {
            *(void **)(&glfw_x11.get_x11_display) =
                dlsym(RTLD_DEFAULT, "glfwGetX11Display");
        }
        if (glfw_x11.get_x11_window == NULL) {
            *(void **)(&glfw_x11.get_x11_window) =
                dlsym(RTLD_DEFAULT, "glfwGetX11Window");
        }
    }
    return glfw_x11.get_platform != NULL
        && glfw_x11.get_current_context != NULL
        && glfw_x11.get_x11_display != NULL
        && glfw_x11.get_x11_window != NULL;
}

bool gdox_window_frame_native_ready(void)
{
    return resolve_glfw_x11()
        && glfw_x11.get_platform() == GDOX_GLFW_PLATFORM_X11
        && glfw_x11.get_current_context() != NULL;
}

void gdox_window_frame_native_update(void)
{
}

void gdox_window_frame_native_drag(int direction)
{
    Display *display;
    GLFWwindow *context;
    Window window;
    Window root;
    Window child;
    int root_x;
    int root_y;
    int x;
    int y;
    unsigned int mask;
    XEvent event;

    if (!resolve_glfw_x11()) {
        return;
    }
    context = glfw_x11.get_current_context();
    display = glfw_x11.get_x11_display();
    if (context == NULL || display == NULL) {
        return;
    }
    window = glfw_x11.get_x11_window(context);
    if (!XQueryPointer(
            display, window, &root, &child, &root_x, &root_y, &x, &y, &mask
        )) {
        return;
    }
    XUngrabPointer(display, CurrentTime);
    memset(&event, 0, sizeof(event));
    event.xclient.type = ClientMessage;
    event.xclient.window = window;
    event.xclient.message_type = XInternAtom(
        display, "_NET_WM_MOVERESIZE", False
    );
    event.xclient.format = 32;
    event.xclient.data.l[0] = root_x;
    event.xclient.data.l[1] = root_y;
    event.xclient.data.l[2] = direction;
    event.xclient.data.l[3] = Button1;
    event.xclient.data.l[4] = 1;
    XSendEvent(
        display,
        root,
        False,
        SubstructureRedirectMask | SubstructureNotifyMask,
        &event
    );

    /* Release GLFW's view of the button while the window manager owns the drag. */
    memset(&event, 0, sizeof(event));
    event.xbutton.type = ButtonRelease;
    event.xbutton.window = window;
    event.xbutton.root = root;
    event.xbutton.time = CurrentTime;
    event.xbutton.x = x;
    event.xbutton.y = y;
    event.xbutton.x_root = root_x;
    event.xbutton.y_root = root_y;
    event.xbutton.state = mask;
    event.xbutton.button = Button1;
    event.xbutton.same_screen = True;
    XSendEvent(display, window, False, ButtonReleaseMask, &event);
    XFlush(display);
}
