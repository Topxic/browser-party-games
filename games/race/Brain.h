#pragma once
// The network that moves the muscles, and how it learns. Everything here gives the same result on
// every machine: no <random>, no <cmath> functions whose last digit differs between systems.

#include "Creature.h"

#include <cstdint>

namespace race {

class Random {
  public:
    explicit Random(uint32_t seed) : state_(seed * 2654435769u + 1) {}
    float uniform() { // 0 to 1, without 1
        state_ ^= state_ << 13, state_ ^= state_ >> 17, state_ ^= state_ << 5;
        return float(state_ >> 8) / float(1 << 24);
    }
    /// Close to a normal distribution with mean 0 and deviation 1.
    float normal() {
        float sum = -6;
        for (int i = 0; i < 12; ++i)
            sum += uniform();
        return sum;
    }

  private:
    uint32_t state_;
};

/// Like tanh.
inline float squash(float x) {
    x = std::clamp(x, -3.f, 3.f);
    return x * (27 + x * x) / (27 + 9 * x * x);
}

using Weights = std::vector<float>;

/// One skill: senses -> 8 cells -> one pull per muscle.
class Brain {
  public:
    static constexpr int kCells = 8;

    static int senses(const Design& d) { return 5 + 2 * int(d.muscles.size()); }
    static int size(const Design& d) {
        return 1 + kCells * (senses(d) + 1) + int(d.muscles.size()) * (kCells + 1);
    }

    /// `step` counts from the start of the skill.
    static void move(const Weights& weights, Creature& creature, int step) {
        const int muscles = int(creature.muscles());
        float sense[5 + 2 * Design::kMaxMuscles];
        const float beat = std::clamp(1.5f + weights[0], 0.3f, 4.f); // per second
        const b2Rot rhythm =
            b2MakeRot(b2UnwindAngle(2 * B2_PI * std::remainder(beat * float(step) * kDt, 1.f)));
        const b2BodyId spine = creature.bones()[0];
        int n = 0;
        sense[n++] = rhythm.s;
        sense[n++] = rhythm.c;
        sense[n++] = b2Body_GetRotation(spine).s;
        sense[n++] = b2Body_GetPosition(spine).y;
        sense[n++] = b2Body_GetLinearVelocity(spine).x * 0.3f;
        for (int i = 0; i < muscles; ++i) {
            sense[n++] = 3 * creature.stretch(i);
            sense[n++] =
                b2Body_GetAngularVelocity(creature.bones()[size_t(i) % creature.bones().size()]) *
                0.1f;
        }
        const float* w = weights.data() + 1;
        float cells[kCells];
        for (float& cell : cells) {
            cell = *w++;
            for (int i = 0; i < n; ++i)
                cell += *w++ * sense[i];
            cell = squash(cell);
        }
        for (int i = 0; i < muscles; ++i) {
            float pull = *w++;
            for (float cell : cells)
                pull += *w++ * cell;
            creature.pull(i, squash(pull));
        }
    }
};

/// Improves the weights of one skill: tries kTries variations, keeps the best kKeep and mixes them.
class Evolution {
  public:
    static constexpr int kTries = 32, kKeep = 6;

    Evolution(int size, uint32_t seed)
        : random_(seed), mean_(size), spread_(size, 0.7f), best_(size) {
        vary();
    }

    const Weights& next() const { return tries_[scores_.size()]; }
    void score(float score) {
        scores_.push_back({score, int(scores_.size())});
        ++attempts_;
        if (scores_.size() == kTries)
            select();
    }

    const Weights& best() const { return best_; }
    float bestScore() const { return bestScore_; }
    int attempts() const { return attempts_; }
    /// Counts the rounds of kTries attempts.
    int round() const { return attempts_ / kTries; }
    /// Call when the same weights would score differently now. `bestScore` is the old one until the
    /// next round of attempts is over.
    void forgetScores() {
        scores_.clear();
        vary();
    }
    /// Starts from another skill instead of from nothing.
    void learnFrom(const Weights& weights) {
        mean_ = best_ = weights;
        forgetScores();
    }

    static constexpr float kNone = -1000;

  private:
    void vary() {
        tries_.assign(kTries, Weights(mean_.size()));
        for (size_t t = 0; t < tries_.size(); ++t)
            for (size_t i = 0; i < mean_.size(); ++i)
                tries_[t][i] = t == 0 ? best_[i] : mean_[i] + spread_[i] * random_.normal();
    }
    void select() {
        std::stable_sort(scores_.begin(), scores_.end(),
                         [](auto a, auto b) { return a.first > b.first; });
        // The best so far is among the tries, so it has to prove itself again every time.
        bestScore_ = scores_[0].first;
        best_ = tries_[scores_[0].second];
        for (size_t i = 0; i < mean_.size(); ++i) {
            float mean = 0, variance = 0;
            for (int k = 0; k < kKeep; ++k)
                mean += tries_[scores_[k].second][i] / kKeep;
            for (int k = 0; k < kKeep; ++k) {
                const float d = tries_[scores_[k].second][i] - mean;
                variance += d * d / kKeep;
            }
            mean_[i] = mean;
            spread_[i] = std::max(0.7f * std::sqrt(variance) + 0.3f * spread_[i], 0.04f);
        }
        scores_.clear();
        vary();
    }

    Random random_;
    Weights mean_, spread_, best_;
    float bestScore_ = kNone;
    int attempts_ = 0;
    std::vector<Weights> tries_;
    std::vector<std::pair<float, int>> scores_;
};

} // namespace race
