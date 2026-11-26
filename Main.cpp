#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <cmath>
#include <cstdio>
#include <algorithm>

const char* vsSrc = R"(
#version 400 core
layout (location = 0) in vec2 aPos;
void main() { gl_Position = vec4(aPos, 0.0, 1.0); }
)";

const char* fsSrc = R"(
#version 400 core
out vec4 FragColor;
uniform vec2  u_resolution;
uniform dvec2 u_center;
uniform double u_scale;
uniform int   u_maxIter;
uniform int   u_mode;      // 0 = Mandelbrot, 1 = Julia
uniform vec2  u_c;

void main() {
    dvec2 uv = (dvec2(gl_FragCoord.xy) - 0.5lf * dvec2(u_resolution)) / double(min(u_resolution.x, u_resolution.y));
    dvec2 p = u_center + uv * u_scale;

    dvec2 z, c;
    if (u_mode == 0) { z = dvec2(0.0); c = p; }
    else             { z = p; c = dvec2(u_c); }

    int i = 0;
    while (i < u_maxIter && dot(z, z) <= 65536.0lf) {
        z = dvec2(z.x*z.x - z.y*z.y, 2.0lf*z.x*z.y) + c;
        i++;
    }

    if (i >= u_maxIter) { FragColor = vec4(0.0, 0.0, 0.02, 1.0); return; }

    float r2 = float(dot(z, z));
    float sm = float(i) - log2(log2(r2)) + 4.0;   // coloração suave
    vec3 col = 0.5 + 0.5 * cos(6.28318 * (sm * 0.02 + vec3(0.0, 0.15, 0.35)));
    FragColor = vec4(col, 1.0);
}
)";

// estado
double centerX = -0.5, centerY = 0.0, scale = 3.0;
int mode = 0;
bool dragging = false;
double lastX = 0, lastY = 0;

void resetView() {
    scale = 3.0;
    centerX = (mode == 0) ? -0.5 : 0.0;
    centerY = 0.0;
}

void getFbScale(GLFWwindow* w, double& sx, double& sy, int& fbw, int& fbh) {
    int ww, wh;
    glfwGetWindowSize(w, &ww, &wh);
    glfwGetFramebufferSize(w, &fbw, &fbh);
    sx = (double)fbw / ww;
    sy = (double)fbh / wh;
}

void scrollCb(GLFWwindow* w, double, double yoff) {
    double sx, sy; int fbw, fbh;
    getFbScale(w, sx, sy, fbw, fbh);
    double cx, cy;
    glfwGetCursorPos(w, &cx, &cy);
    cx *= sx; cy *= sy;
    double m = std::min(fbw, fbh);
    double ux = (cx - fbw * 0.5) / m;
    double uy = ((fbh - cy) - fbh * 0.5) / m;

    double px = centerX + ux * scale;
    double py = centerY + uy * scale;

    scale *= std::pow(0.85, yoff);
    if (scale < 1e-13) scale = 1e-13;   // limite da precisão double
    if (scale > 10.0)  scale = 10.0;

    centerX = px - ux * scale;          // mantém o ponto sob o mouse fixo
    centerY = py - uy * scale;
}

void mouseCb(GLFWwindow* w, int button, int action, int) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        dragging = (action == GLFW_PRESS);
        glfwGetCursorPos(w, &lastX, &lastY);
    }
}

void cursorCb(GLFWwindow* w, double x, double y) {
    if (dragging) {
        double sx, sy; int fbw, fbh;
        getFbScale(w, sx, sy, fbw, fbh);
        double m = std::min(fbw, fbh);
        centerX -= (x - lastX) * sx / m * scale;
        centerY += (y - lastY) * sy / m * scale;
    }
    lastX = x; lastY = y;
}

void keyCb(GLFWwindow* w, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(w, true);
    if (key == GLFW_KEY_R) resetView();
    if (key == GLFW_KEY_M) { mode = 0; resetView(); }
    if (key == GLFW_KEY_J) { mode = 1; resetView(); }
}

unsigned int compileShader(unsigned int type, const char* src) {
    unsigned int s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    int ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(s, 1024, nullptr, log); std::cerr << "Erro shader:\n" << log << "\n"; }
    return s;
}

int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(900, 600, "Fractal", nullptr, nullptr);
    if (!window) { std::cerr << "Sem suporte a OpenGL 4.0\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    // glUniform2d carregado manualmente (funciona mesmo se o glad foi gerado para 3.3)
    typedef void (APIENTRY *PFNUNIFORM2D)(GLint, GLdouble, GLdouble);
    typedef void (APIENTRY *PFNUNIFORM1D)(GLint, GLdouble);
    auto uniform2d = (PFNUNIFORM2D)glfwGetProcAddress("glUniform2d");
    auto uniform1d = (PFNUNIFORM1D)glfwGetProcAddress("glUniform1d");
    if (!uniform2d || !uniform1d) { std::cerr << "GPU sem suporte a double\n"; return -1; }

    glfwSetScrollCallback(window, scrollCb);
    glfwSetMouseButtonCallback(window, mouseCb);
    glfwSetCursorPosCallback(window, cursorCb);
    glfwSetKeyCallback(window, keyCb);

    float quad[] = { -1,-1, 1,-1, -1,1, 1,1 };
    unsigned int VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    unsigned int vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    unsigned int fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);
    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    int ok; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) { char log[1024]; glGetProgramInfoLog(prog, 1024, nullptr, log); std::cerr << "Erro link:\n" << log << "\n"; }
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint locRes = glGetUniformLocation(prog, "u_resolution");
    GLint locCen = glGetUniformLocation(prog, "u_center");
    GLint locSca = glGetUniformLocation(prog, "u_scale");
    GLint locIt  = glGetUniformLocation(prog, "u_maxIter");
    GLint locMod = glGetUniformLocation(prog, "u_mode");
    GLint locC   = glGetUniformLocation(prog, "u_c");

    while (!glfwWindowShouldClose(window)) {
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glUseProgram(prog);

        int iters = (int)std::min(4000.0, 200.0 + 70.0 * std::log2(3.0 / scale));

        glUniform2f(locRes, (float)w, (float)h);
        uniform2d(locCen, centerX, centerY);
        uniform1d(locSca, scale);
        glUniform1i(locIt, iters);
        glUniform1i(locMod, mode);
        glUniform2f(locC, -0.8f, 0.156f);

        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glfwSwapBuffers(window);
        glfwPollEvents();

        char title[128];
        std::snprintf(title, sizeof(title), "%s | zoom %.3gx | iter %d",
                      mode == 0 ? "Mandelbrot" : "Julia", 3.0 / scale, iters);
        glfwSetWindowTitle(window, title);
    }

    glfwTerminate();
    return 0;
}
