#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <iostream>

class Window {
public:
    GLFWwindow* handle = nullptr;
    int         width  = 0, height = 0;

    bool init(const char* title) {
        if (!glfwInit()) {
            std::cerr << "Failed to initialize GLFW\n";
            return false;
        }

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
        glfwWindowHint(GLFW_SAMPLES, 8);
        glfwWindowHint(GLFW_STENCIL_BITS, 8);

        GLFWmonitor*       monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode    = glfwGetVideoMode(monitor);
        width  = mode->width;
        height = mode->height;

        handle = glfwCreateWindow(width, height, title, nullptr, nullptr);
        if (!handle) {
            std::cerr << "Failed to create window\n";
            glfwTerminate();
            return false;
        }

        glfwMakeContextCurrent(handle);
        glfwSwapInterval(1);

        if (glewInit() != GLEW_OK) {
            std::cerr << "Failed to initialize GLEW\n";
            return false;
        }

        glEnable(GL_DEPTH_TEST);
        return true;
    }

    bool shouldClose() const { return glfwWindowShouldClose(handle); }

    void swapAndPoll() {
        glfwSwapBuffers(handle);
        glfwPollEvents();
        glfwGetFramebufferSize(handle, &width, &height);
        glViewport(0, 0, width, height);
    }

    void terminate() { glfwTerminate(); }
};