#include <doctest/doctest.h>

#include "Game.h"

using namespace race;

static void lessons(Game& game, int runs, int jumps) {
    for (int i = 0; i < runs; ++i)
        REQUIRE(game.buy(Skill::Run));
    for (int i = 0; i < jumps; ++i)
        REQUIRE(game.buy(Skill::Jump));
    while (game.training())
        game.work();
}

TEST_CASE("a creature needs two joined bones and a muscle") {
    Design d{{{0, 0}, {1, 0}, {2, 0}, {3, 0}}, {{0, 1}, {2, 3}}, {{0, 1}}};
    CHECK(!d.valid()); // two pieces
    d.bones.push_back({1, 2});
    CHECK(d.valid());
    d.muscles.clear();
    CHECK(!d.valid());
    CHECK(starter().valid());
    for (const auto& rival : rivals())
        CHECK(rival.design.valid());
}

TEST_CASE("removing a bone takes its muscles and lonely nodes with it") {
    Design d = starter(); // the last bone holds the last muscle's end
    const auto before = d;
    d.removeBone(1);
    CHECK(d.bones.size() == before.bones.size() - 1);
    for (auto [a, b] : d.muscles)
        CHECK((a < int(d.bones.size()) && b < int(d.bones.size())));
    for (auto [a, b] : d.bones)
        CHECK((a < int(d.nodes.size()) && b < int(d.nodes.size())));
    while (!d.bones.empty())
        d.removeBone(0);
    CHECK((d.nodes.empty() && d.muscles.empty()));
}

TEST_CASE("coins pay for parts and lessons, and a new body pays the lessons back") {
    Game game;
    const int start = game.coins();
    REQUIRE(game.addBone({0, 1}, {0, 2}));
    CHECK(game.coins() == start - Game::kPartCoins);
    CHECK(!game.addBone({0, 2}, {0, 1})); // the same bone
    CHECK(!game.addBone({0, 1}, {9, 9})); // too long
    REQUIRE(game.removeBone(int(game.design().bones.size()) - 1));
    CHECK(game.coins() == start);

    game.toTraining();
    lessons(game, 1, 0);
    CHECK(game.coins() == start - Game::kLessonCoins);
    game.toBuilding();
    REQUIRE(game.removeMuscle(0));
    CHECK(game.coins() == start + Game::kPartCoins);
    game.toTraining();
    CHECK(game.trainer().evolution(Skill::Run).attempts() == 0);
    while (game.coins() >= Game::kLessonCoins)
        game.buy(Skill::Run);
    CHECK(!game.buy(Skill::Run));
}

TEST_CASE("training makes the starter run and jump") {
    Game game;
    game.toTraining();
    lessons(game, 4, 0);
    CHECK(game.trainer().evolution(Skill::Run).bestScore() > 8);
    lessons(game, 0, 2);
    CHECK(game.trainer().evolution(Skill::Jump).bestScore() > 1.5f);
}

TEST_CASE("the same attempts give the same creature") {
    const auto learn = [] {
        Trainer trainer(starter(), 7);
        for (int i = 0; i < 40; ++i)
            while (!trainer.step(Skill::Run)) {
            }
        return trainer.skills()[0];
    };
    const Weights a = learn();
    CHECK(a == learn());
    // On every machine. Changes with the physics and the senses; then put in the new number.
    uint32_t hash = 2166136261u;
    for (float w : a)
        hash = (hash ^ uint32_t(int32_t(w * 65536))) * 16777619u;
    CHECK(hash == 430520482u);
}

TEST_CASE(
    "Rivals.h is up to date") { // if not: build/desktop-release/race_rivals games/race/Rivals.h
    const auto all = rivals();
    for (size_t i = 0; i < all.size(); ++i) {
        const auto rival = newRival(all[i].design);
        learn(*rival, 1);
        const Skills learned = rival->skills(), stored = Game::rivalSkills(i, 1);
        for (size_t s = 0; s < learned.size(); ++s) {
            REQUIRE(learned[s].size() == stored[s].size());
            float difference = 0;
            for (size_t w = 0; w < learned[s].size(); ++w)
                difference = std::max(difference, std::abs(learned[s][w] - stored[s][w]));
            CHECK(difference < 1 / kWeightScale);
        }
    }
}

TEST_CASE("who falls comes back, and nobody waits for ever") {
    Runner lame; // without training it stays where it is
    lame.design = starter();
    lame.skills = {Weights(size_t(Brain::size(lame.design))),
                   Weights(size_t(Brain::size(lame.design)))};
    Race race(Course{}, {lame});
    while (!race.over())
        race.step();
    CHECK(race.time() == Race::kLimit);
    CHECK(race.runners()[0].creature->centre().y > -3);
}

TEST_CASE("a round ends with a prize and leads to the next") {
    Game game;
    game.toTraining();
    lessons(game, 3, 1);
    const int coins = game.coins();
    game.startRace();
    REQUIRE(game.phase() == Phase::Race);
    while (game.phase() == Phase::Race)
        game.step();
    CHECK(game.coins() == coins + Game::kPrizes[game.place()]);
    game.nextRound();
    CHECK((game.round() == 2 && game.phase() == Phase::Train));
}
