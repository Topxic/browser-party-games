#pragma once
// The rules of the creature race, without drawing, input or clocks: build a creature, spend coins
// on its training, race against others, earn coins for the next round.

#include "Designs.h"
#include "Race.h"
#include "Rivals.h"

#include <memory>

namespace race {

enum class Phase { Build, Train, Race, Result };

class Game {
  public:
    static constexpr int kStartCoins = 60, kPartCoins = 2, kLessonCoins = 5;
    static constexpr int kPrizes[] = {60, 45, 35, 25}; // everybody earns something
    static constexpr int kWaitForOthers = 180;         // steps
    static constexpr float kShortest = 0.25f, kLongest = 2.5f;

    explicit Game(uint32_t seed = 1) : seed_(seed), design_(starter()) {}

    Phase phase() const { return phase_; }
    int round() const { return round_; }
    /// What is left to spend. Coins in a creature are not lost: changing its body pays back the
    /// training, because it has to start over.
    int coins() const {
        return earned_ - cost(design_) - kLessonCoins * (lessons_[0] + lessons_[1]);
    }
    static int cost(const Design& d) { return kPartCoins * int(d.bones.size() + d.muscles.size()); }

    // Building. Each returns whether it changed something.

    bool addBone(b2Vec2 from, b2Vec2 to) {
        const float length = distance(from, to);
        if (phase_ != Phase::Build || design_.bones.size() == Design::kMaxBones ||
            length < kShortest || length > kLongest)
            return false;
        Design d = design_;
        const int a = node(d, from), b = node(d, to);
        for (auto [x, y] : d.bones)
            if ((x == a && y == b) || (x == b && y == a))
                return false;
        d.bones.push_back({a, b});
        return change(std::move(d));
    }
    bool addMuscle(int a, int b) {
        if (phase_ != Phase::Build || a == b || design_.muscles.size() == Design::kMaxMuscles)
            return false;
        for (auto [x, y] : design_.muscles)
            if ((x == a && y == b) || (x == b && y == a))
                return false;
        Design d = design_;
        d.muscles.push_back({a, b});
        return change(std::move(d));
    }
    bool removeBone(int bone) {
        if (phase_ != Phase::Build)
            return false;
        Design d = design_;
        d.removeBone(bone);
        return change(std::move(d));
    }
    bool removeMuscle(int muscle) {
        if (phase_ != Phase::Build)
            return false;
        Design d = design_;
        d.muscles.erase(d.muscles.begin() + muscle);
        return change(std::move(d));
    }
    bool clear() { return phase_ == Phase::Build && change({}); }

    void toTraining() {
        if (phase_ != Phase::Build || !design_.valid())
            return;
        if (!own_)
            own_ = std::make_unique<Trainer>(design_, ++seed_ * 100);
        phase_ = Phase::Train;
    }
    void toBuilding() {
        if (phase_ == Phase::Train && !training())
            phase_ = Phase::Build;
    }

    // Training.

    /// Buys a lesson. Lessons are taken one after the other.
    bool buy(Skill skill) {
        if (phase_ != Phase::Train || coins() < kLessonCoins)
            return false;
        ++lessons_[size_t(skill)];
        todo_.push_back({skill, kLesson});
        return true;
    }
    bool training() const { return !todo_.empty(); }
    Skill lesson() const { return todo_.front().skill; }
    /// Attempts left in all lessons.
    int attemptsLeft() const {
        int sum = 0;
        for (auto& t : todo_)
            sum += t.attempts;
        return sum;
    }
    int lessons(Skill skill) const { return lessons_[size_t(skill)]; }
    const Trainer& trainer() const { return *own_; }

    /// One step of physics for training. Call it as often as there is time. Returns false when
    /// there is nothing to do.
    bool work() {
        if (!training())
            return false;
        auto& [skill, attempts] = todo_.front();
        if (own_->step(skill) && --attempts == 0) {
            if (skill == Skill::Run)
                own_->runChanged();
            todo_.erase(todo_.begin());
        }
        return true;
    }

    // Racing.

    void startRace() {
        if (phase_ != Phase::Train || training())
            return;
        const auto others = rivals();
        std::vector<Runner> runners(1 + others.size());
        runners[0].name = "You";
        runners[0].design = design_;
        runners[0].skills = own_->skills();
        for (size_t i = 0; i < others.size(); ++i) {
            Runner& r = runners[i + 1];
            r.name = others[i].name;
            r.design = others[i].design;
            r.skills = rivalSkills(i, round_);
            r.takeOff = 0.5f + 0.25f * float(i);
        }
        race_ = std::make_unique<Race>(Course::forRound(round_), std::move(runners));
        phase_ = Phase::Race;
    }
    void jump() {
        if (phase_ == Phase::Race)
            race_->jump(0);
    }
    /// One step of the race.
    void step() {
        if (phase_ != Phase::Race)
            return;
        race_->step();
        // Nobody has to wait long for the slow ones.
        const int finished = race_->runners()[0].finished;
        if (!race_->over() && !(finished && race_->time() > finished + kWaitForOthers))
            return;
        const auto order = race_->ranking();
        place_ = int(std::find(order.begin(), order.end(), size_t(0)) - order.begin());
        earned_ += kPrizes[place_];
        phase_ = Phase::Result;
    }
    const Race& race() const { return *race_; }
    /// The player's place in the last race, 0 is first.
    int place() const { return place_; }
    void nextRound() {
        if (phase_ != Phase::Result)
            return;
        ++round_;
        phase_ = Phase::Train;
    }

    const Design& design() const { return design_; }

    /// What a rival has learned by `round`, from Rivals.h.
    static Skills rivalSkills(size_t rival, int round) {
        const auto all = rivals();
        size_t perRound = 0, before = 0;
        for (size_t i = 0; i < all.size(); ++i) {
            const size_t size = 2 * size_t(Brain::size(all[i].design));
            perRound += size;
            if (i < rival)
                before += size;
        }
        const int16_t* w =
            kRivalWeights + perRound * size_t(std::min(round, kRivalRounds) - 1) + before;
        Skills skills;
        for (auto& s : skills) {
            s.resize(size_t(Brain::size(all[rival].design)));
            for (float& weight : s)
                weight = float(*w++) / kWeightScale;
        }
        return skills;
    }

  private:
    struct Lesson {
        Skill skill;
        int attempts;
    };

    static int node(Design& d, b2Vec2 at) {
        for (size_t i = 0; i < d.nodes.size(); ++i)
            if (distance(d.nodes[i], at) < 0.01f)
                return int(i);
        d.nodes.push_back(at);
        return int(d.nodes.size()) - 1;
    }
    bool change(Design d) {
        if (cost(d) > earned_)
            return false;
        design_ = std::move(d);
        lessons_ = {};
        own_.reset();
        return true;
    }

    Phase phase_ = Phase::Build;
    int round_ = 1, earned_ = kStartCoins, place_ = 0;
    std::array<int, 2> lessons_{}; // by Skill
    std::vector<Lesson> todo_;
    uint32_t seed_;
    Design design_;
    std::unique_ptr<Trainer> own_;
    std::unique_ptr<Race> race_;
};

} // namespace race
