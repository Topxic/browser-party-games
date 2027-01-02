#pragma once
// What a player draws (Design), and the same as bodies in a physics world (Creature).

#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace race {

constexpr float kDt = 1 / 60.f;
constexpr int kSubSteps = 4;
constexpr float kBoneRadius = 0.08f;

inline float distance(b2Vec2 a, b2Vec2 b) {
    return b2Length(b2Sub(a, b));
}

/// A creature as it is drawn: bones between two nodes, muscles between the middles of two bones.
/// In metres, y up.
struct Design {
    static constexpr size_t kMaxBones = 10, kMaxMuscles = 12;

    std::vector<b2Vec2> nodes;
    std::vector<std::pair<int, int>> bones, muscles;

    b2Vec2 middle(int bone) const {
        return b2Lerp(nodes[bones[bone].first], nodes[bones[bone].second], 0.5f);
    }

    float width() const {
        float low = 1e9f, high = -1e9f;
        for (auto n : nodes)
            low = std::min(low, n.x), high = std::max(high, n.x);
        return high - low + 2 * kBoneRadius;
    }

    /// Whether it can race: at least two bones and a muscle, and all bones hang together.
    bool valid() const {
        if (bones.size() < 2 || muscles.empty())
            return false;
        std::vector<int> group(nodes.size());
        for (size_t i = 0; i < group.size(); ++i)
            group[i] = int(i);
        for (size_t round = 0; round < bones.size(); ++round)
            for (auto [a, b] : bones)
                group[a] = group[b] = std::min(group[a], group[b]);
        for (auto [a, b] : bones)
            if (group[a] != group[bones[0].first])
                return false;
        return true;
    }

    /// Removes a bone with its muscles, and nodes that no bone uses any more.
    void removeBone(int bone) {
        bones.erase(bones.begin() + bone);
        std::erase_if(muscles, [&](auto m) { return m.first == bone || m.second == bone; });
        for (auto& [a, b] : muscles)
            a -= a > bone, b -= b > bone;
        for (int n = int(nodes.size()) - 1; n >= 0; --n) {
            if (std::any_of(bones.begin(), bones.end(),
                            [&](auto b) { return b.first == n || b.second == n; }))
                continue;
            nodes.erase(nodes.begin() + n);
            for (auto& [a, b] : bones)
                a -= a > n, b -= b > n;
        }
    }

    bool operator==(const Design& o) const {
        return bones == o.bones && muscles == o.muscles &&
               std::equal(nodes.begin(), nodes.end(), o.nodes.begin(), o.nodes.end(),
                          [](b2Vec2 a, b2Vec2 b) { return a.x == b.x && a.y == b.y; });
    }
};

/// The bodies of a design. Creatures run through each other.
class Creature {
  public:
    /// Puts the creature on ground of height 0 with its front at `front`.
    Creature(b2WorldId world, const Design& design, float front) : design_(design) {
        b2Vec2 shift{-1e9f, 1e9f};
        for (auto n : design.nodes)
            shift = {std::max(shift.x, n.x), std::min(shift.y, n.y)};
        shift = {front - kBoneRadius - shift.x, kBoneRadius - shift.y};

        std::vector<int> first(design.nodes.size(), -1); // the first bone at each node
        for (size_t i = 0; i < design.bones.size(); ++i) {
            const b2Vec2 middle = design.middle(int(i));
            auto body = b2DefaultBodyDef();
            body.type = b2_dynamicBody;
            body.position = b2ToPos(b2Add(middle, shift));
            bones_.push_back(b2CreateBody(world, &body));
            auto shape = b2DefaultShapeDef();
            shape.material.friction = 0.9f;
            shape.filter.groupIndex = -1;
            const auto [a, b] = design.bones[i];
            const b2Capsule capsule{b2Sub(design.nodes[a], middle), b2Sub(design.nodes[b], middle),
                                    kBoneRadius};
            b2CreateCapsuleShape(bones_[i], &shape, &capsule);
            for (int node : {a, b}) {
                if (first[node] < 0) {
                    first[node] = int(i);
                    continue;
                }
                auto joint = b2DefaultRevoluteJointDef();
                joint.base.bodyIdA = bones_[first[node]];
                joint.base.bodyIdB = bones_[i];
                joint.base.localFrameA.p = b2Sub(design.nodes[node], design.middle(first[node]));
                joint.base.localFrameB.p = b2Sub(design.nodes[node], middle);
                joint.enableLimit = true;
                joint.lowerAngle = -kBend, joint.upperAngle = kBend;
                b2CreateRevoluteJoint(world, &joint);
            }
        }
        for (auto b : bones_)
            weight_ += 10 * b2Body_GetMass(b);
        for (auto [a, b] : design.muscles) {
            auto joint = b2DefaultDistanceJointDef();
            joint.base.bodyIdA = bones_[a];
            joint.base.bodyIdB = bones_[b];
            joint.base.collideConnected = true;
            joint.length = std::max(distance(design.middle(a), design.middle(b)), 0.05f);
            joint.enableSpring = true;
            joint.hertz = kStiffness;
            joint.dampingRatio = 0.7f;
            rest_.push_back(joint.length);
            muscles_.push_back(b2CreateDistanceJoint(world, &joint));
        }
        tense(false);
    }

    /// Only needed where the world lives on.
    void remove() {
        for (auto b : bones_)
            b2DestroyBody(b);
    }

    const Design& design() const { return design_; }
    const std::vector<b2BodyId>& bones() const { return bones_; }
    size_t muscles() const { return muscles_.size(); }

    /// A jump tenses all muscles more than running does.
    void tense(bool jump) {
        const float force = weight_ * (jump ? kJumpForce : kForce);
        for (auto m : muscles_) {
            b2DistanceJoint_SetSpringHertz(m, jump ? kJumpStiffness : kStiffness);
            b2DistanceJoint_SetSpringForceRange(m, -force, force);
        }
    }
    /// `pull` from -1 (short) to 1 (long).
    void pull(size_t muscle, float pull) {
        b2DistanceJoint_SetRestLength(muscles_[muscle], rest_[muscle] * (1 + 0.35f * pull));
    }
    /// How much longer than at rest a muscle is, as a part of its length.
    float stretch(size_t muscle) const {
        return b2DistanceJoint_GetCurrentLength(muscles_[muscle]) / rest_[muscle] - 1;
    }

    /// Both ends of a bone in the world.
    std::pair<b2Vec2, b2Vec2> ends(size_t bone) const {
        const auto [a, b] = design_.bones[bone];
        const b2Vec2 middle = design_.middle(int(bone));
        return {b2Body_GetWorldPoint(bones_[bone], b2Sub(design_.nodes[a], middle)),
                b2Body_GetWorldPoint(bones_[bone], b2Sub(design_.nodes[b], middle))};
    }
    b2Vec2 centre() const {
        b2Vec2 sum{0, 0};
        for (auto b : bones_)
            sum = b2Add(sum, b2Body_GetPosition(b));
        return b2MulSV(1.f / float(bones_.size()), sum);
    }
    float front() const {
        float x = -1e9f;
        for (size_t i = 0; i < bones_.size(); ++i)
            x = std::max({x, ends(i).first.x, ends(i).second.x});
        return x + kBoneRadius;
    }

  private:
    static constexpr float kStiffness = 7, kJumpStiffness = 10; // of the muscles, in hertz
    static constexpr float kForce = 4,
                           kJumpForce = 9; // most a muscle can do, in weights of the creature
    static constexpr float kBend = 1.0f;   // how far a joint turns each way, in radians

    Design design_;
    std::vector<b2BodyId> bones_;
    std::vector<b2JointId> muscles_;
    std::vector<float> rest_;
    float weight_ = 0;
};

} // namespace race
