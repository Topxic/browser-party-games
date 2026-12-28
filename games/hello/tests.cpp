#include <doctest/doctest.h>

#include "Game.h"

using hello::Game;

TEST_CASE("a tap adds a ball where it happened") {
    Game game;
    game.add({0.3f, 0.7f});
    REQUIRE(game.balls().size() == 2);
    CHECK(game.balls().back().position == glm::vec2(0.3f, 0.7f));
}

TEST_CASE("the oldest ball goes when there are too many") {
    Game game;
    for (size_t i = 0; i < Game::kMaxBalls; ++i) game.add({0.5f, 0.5f});
    CHECK(game.balls().size() == Game::kMaxBalls);
    CHECK(game.balls().front().colour == 1);
}

TEST_CASE("balls stay in the field, also when it gets narrower") {
    Game game;
    game.setWidth(2);
    game.add({1.9f, 0.1f});
    for (int frame = 0; frame < 600; ++frame) {
        if (frame == 300) game.setWidth(0.5f);
        game.update(1 / 60.f);
        for (const auto& ball : game.balls()) {
            CHECK(ball.position.x >= ball.radius);
            CHECK(ball.position.x <= game.width() - ball.radius);
            CHECK(ball.position.y >= ball.radius);
            CHECK(ball.position.y <= 1 - ball.radius);
        }
    }
}
