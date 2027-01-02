#pragma once
// Creatures that come with the game.

#include "Trainer.h"

#include <memory>

namespace race {

/// What a new player starts from.
inline Design starter() {
    return {{{0, 1}, {1.5f, 1}, {-0.25f, 0.5f}, {0, 0}, {1.75f, 0}},
            {{0, 1}, {0, 2}, {2, 3}, {1, 4}},
            {{0, 1}, {1, 2}, {0, 3}}};
}

struct Rival {
    const char* name;
    Design design;
};

inline std::vector<Rival> rivals() {
    return {
        {"Dog",
         {{{0, 1.25f}, {2, 1.25f}, {-0.25f, 0.5f}, {0, 0}, {1.75f, 0.5f}, {2, 0}},
          {{0, 1}, {0, 2}, {2, 3}, {1, 4}, {4, 5}},
          {{0, 1}, {1, 2}, {0, 3}, {3, 4}}}},
        {"Worm",
         {{{0, 0}, {0.75f, 0.5f}, {1.5f, 0}, {2.25f, 0.5f}, {3, 0}},
          {{0, 1}, {1, 2}, {2, 3}, {3, 4}},
          {{0, 1}, {1, 2}, {2, 3}}}},
        {"Spider",
         {{{1, 0.75f}, {0, 1}, {-0.5f, 0}, {2, 1}, {2.5f, 0}},
          {{0, 1}, {1, 2}, {0, 3}, {3, 4}},
          {{0, 1}, {2, 3}, {0, 2}, {1, 2}, {0, 3}}}},
    };
}

// The rivals are trained beforehand, because a phone would take longer for them than for the
// player's own creature. tools/train_rivals.cpp writes what they learned to Rivals.h, one lesson in
// each skill more for every round.

constexpr int kRivalRounds = 5, kLesson = 3 * Evolution::kTries; // attempts in a lesson
constexpr float kWeightScale = 4096;                             // of the whole numbers in Rivals.h

inline std::unique_ptr<Trainer> newRival(const Design& design) {
    return std::make_unique<Trainer>(design, 2027);
}
/// Takes the lessons up to `round`.
inline void learn(Trainer& rival, int round) {
    const auto practise = [&](Skill skill, int lessons) {
        while (rival.evolution(skill).attempts() < kLesson * lessons)
            rival.step(skill);
    };
    practise(Skill::Run, 1 + round);
    rival.runChanged();
    practise(Skill::Jump, round);
}

} // namespace race
