#pragma once
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <bitgui/hud_control.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace example_drawing {
struct Point { int x, y; };

// Both hosts use the same scanline coverage and vertex batching.
template<class Span>
inline void fill_polygon(const std::vector<Point>& points, Span span) {
    auto limits = std::minmax_element(points.begin(), points.end(),
        [](Point p, Point q) { return p.y < q.y; });
    std::vector<double> crossings;
    for (int y = limits.first->y; y < limits.second->y; ++y) {
        crossings.clear();
        Point p = points.back();
        for (Point q : points) {
            if ((p.y > y) != (q.y > y))
                crossings.push_back(p.x + (y + .5 - p.y)*(q.x-p.x)/(q.y-p.y));
            p = q;
        }
        std::sort(crossings.begin(), crossings.end());
        for (size_t i = 1; i < crossings.size(); i += 2) {
            int left = static_cast<int>(std::ceil(crossings[i-1] - .5));
            int right = static_cast<int>(std::ceil(crossings[i] - .5));
            if (right > left) span(left, y, right-left);
        }
    }
}

inline void flush(SDL_Window* window, bitgui::Canvas& canvas, const bitgui::CalloutRow* clip) {
    // Match SDL window coordinates at every pixel density.
    int w, h, pixelWidth, pixelHeight;
    if (!SDL_GetWindowSize(window, &w, &h) ||
        !SDL_GetWindowSizeInPixels(window, &pixelWidth, &pixelHeight))
        throw std::runtime_error(SDL_GetError());
    glViewport(0, 0, pixelWidth, pixelHeight);
    if (!clip || w <= 0 || h <= 0) {
        canvas.flush(w, h);
        return;
    }
    const auto px = [&](int x) { return int(std::lround(double(x) * pixelWidth / w)); };
    const auto py = [&](int y) { return int(std::lround(double(y) * pixelHeight / h)); };
    const bool alreadyClipped = glIsEnabled(GL_SCISSOR_TEST);
    GLint previous[4];
    glGetIntegerv(GL_SCISSOR_BOX, previous);
    glEnable(GL_SCISSOR_TEST);
    int left = px(clip->x), bottom = py(clip->y);
    glScissor(left, bottom, px(clip->x + clip->width) - left, py(clip->y + clip->height) - bottom);
    canvas.flush(w, h);
    glScissor(previous[0], previous[1], previous[2], previous[3]);
    if (!alreadyClipped) glDisable(GL_SCISSOR_TEST);
}
}
