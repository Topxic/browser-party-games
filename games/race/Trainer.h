#pragma once
// Practice for one creature: attempts at running and at jumping, a few physics steps at a time.

#include "Brain.h"

#include <array>
#include <optional>

namespace race {

enum class Skill { Run, Jump };
using Skills = std::array<Weights, 2>; // by Skill

constexpr int kJumpSteps = 54; // a jump takes over the muscles this long

inline void addGround(b2WorldId world, float from, float to) {
    auto body = b2DefaultBodyDef();
    body.position = b2ToPos({(from + to) / 2, -2});
    auto shape = b2DefaultShapeDef();
    shape.material.friction = 0.9f;
    const auto box = b2MakeBox((to - from) / 2, 2);
    b2CreatePolygonShape(b2CreateBody(world, &body), &shape, &box);
}

inline b2WorldId makeWorld() {
    auto def = b2DefaultWorldDef();
    def.enableSleep = false;
    return b2CreateWorld(&def);
}

/// Every attempt at a skill is made of a few runs that start a little differently, so that a
/// creature learns to cope instead of learning one lucky run by heart.
class Trainer {
  public:
    Trainer(const Design& design, uint32_t seed)
        : design_(design), seed_(seed), evolutions_{Evolution(Brain::size(design), seed),
                                                    Evolution(Brain::size(design), seed + 1)} {}
    ~Trainer() { end(); }
    Trainer(const Trainer&) = delete;
    Trainer& operator=(const Trainer&) = delete;

    /// Simulates one step of the current attempt. Returns true when that ended an attempt.
    bool step(Skill skill) {
        if (skill != skill_)
            skill_ = skill, restart();
        if (!creature_)
            begin();
        ++time_;
        Evolution& evolution = evolutions_[size_t(skill)];
        if (skill == Skill::Run) {
            Brain::move(evolution.next(), *creature_, time_ + offset_);
        } else {
            if (takeOff_ < 0 && creature_->front() > kEdge - early_)
                takeOff_ = time_;
            const bool jump = takeOff_ >= 0 && time_ - takeOff_ < kJumpSteps;
            creature_->tense(jump);
            if (jump)
                Brain::move(evolution.next(), *creature_, time_ - takeOff_ + 1);
            else
                Brain::move(evolutions_[0].best(), *creature_, time_ + offset_);
        }
        b2World_Step(world_, kDt, kSubSteps);
        const b2Vec2 at = creature_->centre();
        float score;
        if (skill == Skill::Run) {
            if (time_ < kRunSteps)
                return false;
            score = at.x - start_;
        } else {
            // A long jump off an edge: how far it gets before it falls below the ground. Worse
            // still if it never reached the edge.
            if (at.y > 0 && time_ < kRunSteps)
                return false;
            score = at.x - kEdge - (at.y > 0 ? 3.f : 0.f);
        }
        end();
        total_ += score, worst_ = repeat_ ? std::min(worst_, score) : score;
        if (++repeat_ < kRepeats)
            return false;
        evolution.score((total_ / kRepeats + worst_) / 2);
        repeat_ = 0, total_ = 0;
        return true;
    }

    /// Running changed, so old jumps would go differently.
    void runChanged() {
        if (evolutions_[1].attempts() == 0)
            evolutions_[1].learnFrom(evolutions_[0].best());
        else
            evolutions_[1].forgetScores();
        restart();
    }

    const Evolution& evolution(Skill skill) const { return evolutions_[size_t(skill)]; }
    Skills skills() const { return {evolutions_[0].best(), evolutions_[1].best()}; }
    const Design& design() const { return design_; }

    static constexpr int kRunSteps = 360, kRepeats = 2;
    static constexpr float kEdge = 2.5f;

  private:
    void begin() {
        world_ = makeWorld();
        addGround(world_, -20, skill_ == Skill::Run ? 200 : kEdge);
        creature_.emplace(world_, design_, 0.f);
        start_ = creature_->centre().x;
        time_ = 0, takeOff_ = -1;
        // The same for all tries that are compared with each other.
        Random random(seed_ + 1000 * uint32_t(evolutions_[size_t(skill_)].round()) +
                      uint32_t(repeat_));
        offset_ = repeat_ ? int(random.uniform() * 60) : 0;
        early_ = (float(repeat_) + random.uniform()) * 1.4f / kRepeats +
                 0.1f; // a player does not tap to the centimetre
        const b2Vec2 push{repeat_ ? random.normal() * 0.3f : 0.f, 0};
        for (auto b : creature_->bones())
            b2Body_SetLinearVelocity(b, push);
    }
    void end() {
        if (creature_)
            b2DestroyWorld(world_);
        creature_.reset();
    }
    void restart() { repeat_ = 0, total_ = 0, end(); }

    Design design_;
    uint32_t seed_;
    std::array<Evolution, 2> evolutions_;
    Skill skill_ = Skill::Run;
    b2WorldId world_{};
    std::optional<Creature> creature_;
    float start_ = 0, total_ = 0, worst_ = 0, early_ = 0;
    int time_ = 0, takeOff_ = -1, repeat_ = 0, offset_ = 0;
};

} // namespace race
