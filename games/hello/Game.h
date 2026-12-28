#pragma once
// The rules of "hello", without any drawing or input, so that they can be tested without a window
// and, for a multiplayer game, run on a server as well.

#include <glm/glm.hpp>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace hello {

struct Ball {
    glm::vec2 position{0}, velocity{0};
    float radius = 0.06f;
    uint32_t colour = 0; // counts up with every ball
};

/// Balls that bounce around a field which is 1 high and `width` wide, with y pointing down.
class Game {
public:
    static constexpr size_t kMaxBalls = 32; // as in shaders/balls.frag

    Game() { add({0.5f, 0.5f}); }

    /// Throws in a ball. When there are too many, the oldest one goes.
    void add(glm::vec2 position) {
        if (balls_.size() == kMaxBalls) balls_.erase(balls_.begin());
        const float side = added_ % 2 ? -1.f : 1.f;
        balls_.push_back({position, {side * 0.35f, -0.5f}, 0.06f, added_++});
    }

    void setWidth(float width) { width_ = width; }

    void update(float dt) {
        const glm::vec2 field(width_, 1);
        for (Ball& ball : balls_) {
            ball.position += ball.velocity * dt;
            for (int axis = 0; axis < 2; ++axis) {
                const float low = ball.radius, high = std::max(low, field[axis] - ball.radius);
                float& p = ball.position[axis];
                float& v = ball.velocity[axis];
                if ((p < low && v < 0) || (p > high && v > 0)) v = -v;
                p = std::clamp(p, low, high);
            }
        }
    }

    const std::vector<Ball>& balls() const { return balls_; }
    float width() const { return width_; }

private:
    std::vector<Ball> balls_;
    float width_ = 1;
    uint32_t added_ = 0;
};

} // namespace hello
