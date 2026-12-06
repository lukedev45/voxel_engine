#pragma once
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <string>

class Window {
public:
    GLFWwindow* handle;
    int width, height; // framebuffer size in pixels (can differ from window size on scaled displays)

    Window(int width, int height, const std::string& title);
    ~Window();

    // GLFW keeps a pointer to this object for the resize callback, so it must not be copied or moved.
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool shouldClose() const;
    void swapAndPoll() const;
    bool isKeyPressed(int key) const;
    bool isMinimized() const { return width == 0 || height == 0; }
    float getAspectRatio() const { return height > 0 ? (float)width / (float)height : 1.0f; }
};
