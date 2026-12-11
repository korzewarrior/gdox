#include "ui/window_frame_native.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* raylib embeds GLFW without exposing its headers. */
typedef struct GLFWwindow GLFWwindow;
extern GLFWwindow *glfwGetCurrentContext(void);
extern HWND glfwGetWin32Window(GLFWwindow *window);

static HWND window_handle(void)
{
    GLFWwindow *context = glfwGetCurrentContext();
    return context != NULL ? glfwGetWin32Window(context) : NULL;
}

bool gdox_window_frame_native_ready(void)
{
    return window_handle() != NULL;
}

void gdox_window_frame_native_update(void)
{
}

void gdox_window_frame_native_drag(int direction)
{
    static const WPARAM commands[] = {
        SC_SIZE | WMSZ_TOPLEFT,
        SC_SIZE | WMSZ_TOP,
        SC_SIZE | WMSZ_TOPRIGHT,
        SC_SIZE | WMSZ_RIGHT,
        SC_SIZE | WMSZ_BOTTOMRIGHT,
        SC_SIZE | WMSZ_BOTTOM,
        SC_SIZE | WMSZ_BOTTOMLEFT,
        SC_SIZE | WMSZ_LEFT,
        SC_MOVE | HTCAPTION,
    };
    const HWND window = window_handle();

    if (window == NULL || direction < 0
        || (size_t)direction >= sizeof(commands) / sizeof(commands[0])) {
        return;
    }
    ReleaseCapture();
    (void)SendMessageW(window, WM_SYSCOMMAND, commands[direction], 0);
}
