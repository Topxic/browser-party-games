#pragma once
// The race: creatures run over a course with gaps, each in a world of its own so that
// they cannot get in each other's way, and so that a run does not depend on who else takes part.

#include "Trainer.h"

#include <string>

namespace race {

struct Gap {
    float from, width;
};

struct Course {
    float length = 32;
    std::vector<Gap> gaps = {{9, 1.0f}, {17, 1.3f}, {25, 1.6f}};

    /// Gaps get wider with every round.
    static Course forRound(int round) {
        Course course;
        for (auto& gap : course.gaps)
            gap.width += 0.15f * float(std::min(round - 1, 6));
        return course;
    }
};

struct Runner {
    std::string name;
    Design design;
    Skills skills;
    /// The computer jumps this far before a gap; the player (0) jumps when told to.
    float takeOff = 0;

    b2WorldId world{};
    std::optional<Creature> creature;
    int time = 0;     // steps since it was last put on its feet
    int jump = 0;     // steps left of the current jump
    int wait = 0;     // steps until it is put back on its feet
    int falls = 0;    // into the current gap
    float best = 0;   // front of the creature, the furthest so far
    int progress = 0; // step in which `best` last moved on
    int finished = 0; // step of the finish, 0 = not yet
};

class Race {
  public:
    static constexpr int kFallWait = 45, kStuck = 120, kLimit = 60 * 60, kLifts = 2, kRunOut = 40;
    static constexpr float kFallen = -0.6f;

    Race(Course course, std::vector<Runner> runners)
        : course_(std::move(course)), runners_(std::move(runners)) {
        for (auto& r : runners_) {
            r.world = makeWorld();
            float from = -20;
            for (auto gap : course_.gaps) {
                addGround(r.world, from, gap.from);
                from = gap.from + gap.width;
            }
            addGround(r.world, from, course_.length + 60);
            place(r, 0);
        }
    }
    ~Race() {
        for (auto& r : runners_)
            b2DestroyWorld(r.world);
    }
    Race(const Race&) = delete;
    Race& operator=(const Race&) = delete;

    /// Starts a jump, unless the creature is in one or has fallen.
    void jump(size_t runner) {
        Runner& r = runners_[runner];
        if (r.jump == 0 && r.wait == 0)
            r.jump = kJumpSteps;
    }

    void step() {
        ++time_;
        for (size_t i = 0; i < runners_.size(); ++i)
            control(i);
        for (auto& r : runners_) {
            if (r.finished && time_ > r.finished + kRunOut)
                continue;
            b2World_Step(r.world, kDt, kSubSteps);
            judge(r);
        }
    }

    bool over() const {
        return time_ >= kLimit || std::all_of(runners_.begin(), runners_.end(),
                                              [](auto& r) { return r.finished > 0; });
    }
    /// The runners from first to last.
    std::vector<size_t> ranking() const {
        std::vector<size_t> order(runners_.size());
        for (size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            const Runner &x = runners_[a], &y = runners_[b];
            if (x.finished && y.finished)
                return x.finished < y.finished;
            if (x.finished || y.finished)
                return x.finished > 0;
            return x.best > y.best;
        });
        return order;
    }

    const Course& course() const { return course_; }
    const std::vector<Runner>& runners() const { return runners_; }
    int time() const { return time_; }

  private:
    void place(Runner& r, float front) {
        if (r.creature)
            r.creature->remove();
        r.creature.emplace(r.world, r.design, front);
        r.time = r.jump = r.wait = 0;
        r.progress = time_;
    }

    void control(size_t i) {
        Runner& r = runners_[i];
        if (r.finished) { // out of breath
            for (size_t m = 0; m < r.creature->muscles(); ++m)
                r.creature->pull(m, 0);
            return;
        }
        if (r.wait > 0) {
            if (--r.wait == 0)
                recover(r);
            return;
        }
        ++r.time;
        if (r.takeOff > 0)
            for (auto gap : course_.gaps) {
                const float ahead = gap.from - r.creature->front();
                if (ahead > 0 && ahead < r.takeOff)
                    jump(i);
            }
        r.creature->tense(r.jump > 0);
        if (r.jump > 0) {
            Brain::move(r.skills[size_t(Skill::Jump)], *r.creature, kJumpSteps - r.jump + 1);
            --r.jump;
        } else {
            Brain::move(r.skills[size_t(Skill::Run)], *r.creature, r.time);
        }
    }

    void judge(Runner& r) {
        if (r.wait > 0 || r.finished)
            return;
        const float front = r.creature->front();
        if (front > r.best + 0.2f)
            r.best = front, r.progress = time_;
        if (front >= course_.length)
            r.finished = time_;
        if (r.creature->centre().y < kFallen || time_ - r.progress > kStuck) {
            r.wait = kFallWait;
            r.jump = 0;
        }
    }

    /// Back on its feet: in front of the gap it fell into, behind that after the second fall, or
    /// where it got stuck.
    void recover(Runner& r) {
        const float x = r.creature->centre().x;
        const bool fell = r.creature->centre().y < kFallen;
        const float front = std::min(r.best, x + 1);
        for (auto gap : course_.gaps) {
            const float behind =
                gap.from + gap.width + 0.3f + r.design.width(); // with all feet on the ground
            if (fell ? x < gap.from - 1.5f || x > gap.from + gap.width + 1.5f
                     : front < gap.from || front > behind)
                continue;
            const bool lift = !fell || ++r.falls == kLifts;
            if (lift)
                r.falls = 0;
            return place(r, lift ? behind : gap.from - 3);
        }
        place(r, front);
    }

    Course course_;
    std::vector<Runner> runners_;
    int time_ = 0;
};

} // namespace race
