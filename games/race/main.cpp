// The creature race: draws the game and turns taps and drags into calls of Game.h.
#include "Game.h"

#include "plr/platform/App.h"
#include "plr/rhi/Device.h"

#include <imgui.h>

#include <chrono>
#include <cstdio>
#include <string>

using namespace plr;
using namespace race;

namespace {

constexpr ImU32 kSky = IM_COL32(30, 26, 56, 255), kSoil = IM_COL32(66, 50, 104, 255),
                kGrass = IM_COL32(126, 211, 140, 255), kInk = IM_COL32(244, 240, 255, 255),
                kSoft = IM_COL32(176, 166, 208, 255), kBone = IM_COL32(250, 244, 228, 255),
                kMuscle = IM_COL32(240, 92, 104, 255), kCoin = IM_COL32(255, 205, 84, 255),
                kButton = IM_COL32(74, 62, 128, 255), kMain = IM_COL32(92, 178, 110, 255),
                kOff = IM_COL32(50, 44, 84, 255);
constexpr ImU32 kRunners[] = {kBone, IM_COL32(110, 180, 255, 255), IM_COL32(255, 170, 90, 255),
                              IM_COL32(200, 130, 255, 255)};

ImU32 fade(ImU32 colour, float alpha) {
    return (colour & ~IM_COL32_A_MASK) |
           (ImU32(float(colour >> IM_COL32_A_SHIFT) * alpha) << IM_COL32_A_SHIFT);
}

/// Where metres are on the screen.
struct View {
    ImVec2 origin; // of (0, 0)
    float scale;   // pixels per metre
    ImVec2 operator()(b2Vec2 p) const { return {origin.x + p.x * scale, origin.y - p.y * scale}; }
    b2Vec2 back(ImVec2 p) const { return {(p.x - origin.x) / scale, (origin.y - p.y) / scale}; }
};

class RaceApp final : public platform::App {
  public:
    void onInit(rhi::Device& device) override {
        device_ = &device;
        font_ = ImGui::GetIO().Fonts->AddFontDefaultVector();
    }

    void onUpdate(float dt, const platform::InputState&) override {
        // A fixed step, so that a race goes the same way at every frame rate.
        owed_ = std::min(owed_ + dt, 4 * kDt);
        for (; owed_ >= kDt; owed_ -= kDt) {
            game_.step();
            if (demo_)
                stepDemo();
        }
        // Training uses what is left of the frame.
        const auto start = std::chrono::steady_clock::now();
        const auto time = std::chrono::milliseconds(11);
        while (std::chrono::steady_clock::now() - start < time)
            for (int i = 0; i < 20; ++i)
                if (!game_.work())
                    return;
    }

    void onRender() override {
        auto encoder = device_->createCommandEncoder();
        rhi::RenderPassDesc pass; // a null target is the window
        const ImVec4 sky = ImGui::ColorConvertU32ToFloat4(kSky);
        pass.colorAttachments = {{nullptr, rhi::LoadOp::Clear, {sky.x, sky.y, sky.z, 1}}};
        encoder->beginRenderPass(pass)->end();
        device_->submit(*encoder);
    }

    // ImGui only lends its lines, text and mouse here; there are no windows.
    void onGui() override {
        draw_ = ImGui::GetBackgroundDrawList();
        size_ = ImGui::GetIO().DisplaySize;
        unit_ = std::clamp(std::min(size_.x / 24, size_.y / 30), 12.f, 26.f);
        mouse_ = ImGui::GetIO().MousePos;
        pressed_ = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        released_ = ImGui::IsMouseReleased(ImGuiMouseButton_Left);
        switch (game_.phase()) {
        case Phase::Build:
            build();
            break;
        case Phase::Train:
            train();
            break;
        case Phase::Race:
            runRace();
            break;
        case Phase::Result:
            result();
            break;
        }
    }

  private:
    enum class Tool { Bone, Muscle, Erase };

    // Pieces of the interface. Sizes are in units of the text height.

    void text(ImVec2 at, const std::string& s, ImU32 colour = kInk, float size = 1,
              float align = 0) {
        const float px = unit_ * size;
        const ImVec2 box = font_->CalcTextSizeA(px, FLT_MAX, 0, s.c_str());
        draw_->AddText(font_, px, {at.x - box.x * align, at.y}, colour, s.c_str());
    }

    /// Returns true when it is pressed. `enabled` only changes the look and blocks the press.
    bool button(ImVec2 at, ImVec2 size, const std::string& label, const std::string& note,
                ImU32 colour, bool enabled = true) {
        const ImVec2 end{at.x + size.x, at.y + size.y};
        draw_->AddRectFilled(at, end, enabled ? colour : kOff, unit_ * 0.5f);
        const ImU32 ink = enabled ? kInk : kSoft;
        const float middle = at.x + size.x / 2,
                    top = at.y + size.y / 2 - unit_ * (note.empty() ? 0.55f : 1.05f);
        text({middle, top}, label, ink, 1.1f, 0.5f);
        if (!note.empty())
            text({middle, top + unit_ * 1.25f}, note, fade(ink, 0.8f), 0.8f, 0.5f);
        const bool inside =
            mouse_.x >= at.x && mouse_.x < end.x && mouse_.y >= at.y && mouse_.y < end.y;
        return pressed_ && inside && enabled;
    }

    /// Button `i` of `n` in a row along the bottom; row 0 is the lowest.
    bool barButton(int row, int i, int n, const std::string& label, const std::string& note,
                   ImU32 colour, bool enabled = true) {
        const float gap = unit_ * 0.5f, width = std::min(size_.x, unit_ * 32) - 2 * gap,
                    left = (size_.x - width) / 2;
        const float each = (width - gap * float(n - 1)) / float(n);
        return button({left + float(i) * (each + gap), barTop(row + 1) + gap},
                      {each, unit_ * kRow - gap}, label, note, colour, enabled);
    }
    float barTop(int rows) const { return size_.y - unit_ * (kRow * float(rows) + 0.5f); }

    void header(const std::string& title, const std::string& hint) {
        text({unit_, unit_ * 0.7f}, title, kInk, 1.5f);
        text({unit_, unit_ * 2.6f}, hint, kSoft, 0.9f);
        const ImVec2 coin{size_.x - unit_ * 1.5f, unit_ * 1.5f};
        draw_->AddCircleFilled(coin, unit_ * 0.6f, kCoin);
        text({coin.x - unit_, unit_ * 0.85f}, std::to_string(game_.coins()), kCoin, 1.3f, 1);
    }

    void bone(ImVec2 a, ImVec2 b, float scale, ImU32 colour) {
        const float r = kBoneRadius * scale;
        draw_->AddLine(a, b, colour, 1.4f * r);
        draw_->AddCircleFilled(a, r, colour);
        draw_->AddCircleFilled(b, r, colour);
    }

    void creature(const Creature& c, const View& view, ImU32 colour, float alpha) {
        const auto& d = c.design();
        for (auto [a, b] : d.muscles) {
            const auto A = c.ends(size_t(a)), B = c.ends(size_t(b));
            draw_->AddLine(view(b2Lerp(A.first, A.second, 0.5f)),
                           view(b2Lerp(B.first, B.second, 0.5f)), fade(kMuscle, alpha),
                           0.09f * view.scale);
        }
        for (size_t i = 0; i < d.bones.size(); ++i)
            bone(view(c.ends(i).first), view(c.ends(i).second), view.scale, fade(colour, alpha));
    }

    /// Ground with its gaps, a mark every five metres, and the goal.
    void ground(const View& view, const Course& course, float bottom) {
        float from = view.back({0, 0}).x - 1;
        const float end = view.back({size_.x, 0}).x + 1;
        const auto piece = [&](float a, float b) {
            if (b <= from || a >= end)
                return;
            const ImVec2 A = view({std::max(a, from), 0}), B = view({std::min(b, end), 0});
            draw_->AddRectFilled(A, {B.x, bottom}, kSoil);
            draw_->AddRectFilled(A, {B.x, A.y + unit_ * 0.25f}, kGrass);
        };
        float start = -1000;
        for (auto gap : course.gaps)
            piece(start, gap.from), start = gap.from + gap.width;
        piece(start, 1e6f);
        for (float x = std::max(0.f, std::ceil(from / 5) * 5); x < end && x < course.length; x += 5)
            text({view({x, 0}).x, view({x, 0}).y + unit_ * 0.5f}, std::to_string(int(x)) + " m",
                 kSoft, 0.8f, 0.5f);
        if (course.length > from && course.length < end)
            for (int i = 0; i < 24; ++i) { // a chequered post
                const float s = 0.15f * view.scale;
                const ImVec2 at =
                    view({course.length + 0.15f * float(i % 2), 0.15f * float(i / 2)});
                draw_->AddRectFilled({at.x, at.y - s}, {at.x + s, at.y},
                                     (i / 2 + i) % 2 ? kSky : kInk);
            }
    }

    // The screens.

    void build() {
        header("Build your creature",
               tool_ == Tool::Bone     ? "Drag from point to point to add a bone."
               : tool_ == Tool::Muscle ? "Drag from one bone to another."
                                       : "Tap a bone or a muscle to remove it.");
        const Design& d = game_.design();
        const float top = unit_ * 4.3f, bottom = barTop(2) - unit_;
        constexpr float kWide = 4, kHigh = 3, kGrid = 0.25f;
        View view;
        view.scale = std::min((size_.x - 2 * unit_) / kWide, (bottom - top) / kHigh);
        view.origin = {(size_.x - kWide * view.scale) / 2, (top + bottom + kHigh * view.scale) / 2};
        // The drawing is kept around the middle of the field.
        const b2Vec2 shift{1, 0.5f};
        const auto screen = [&](b2Vec2 p) { return view(b2Add(p, shift)); };
        for (int x = 0; x <= int(kWide / kGrid); ++x)
            for (int y = 0; y <= int(kHigh / kGrid); ++y)
                draw_->AddCircleFilled(view({float(x) * kGrid, float(y) * kGrid}),
                                       x % 4 || y % 4 ? 1.5f : 2.5f, fade(kSoft, 0.5f));

        const b2Vec2 at = b2Sub(view.back(mouse_), shift);
        const auto snap = [&](b2Vec2 p) {
            return b2Vec2{std::round(p.x / kGrid) * kGrid, std::round(p.y / kGrid) * kGrid};
        };
        const auto inField = [&](b2Vec2 p) {
            return p.x >= -shift.x && p.x <= kWide - shift.x && p.y >= -shift.y &&
                   p.y <= kHigh - shift.y;
        };
        const float reach = 1.6f * unit_ / view.scale; // of a finger
        const int nearBone = nearest(int(d.bones.size()), at, reach, [&](int i) {
            return std::pair{d.nodes[d.bones[i].first], d.nodes[d.bones[i].second]};
        });
        const int nearMuscle = nearest(int(d.muscles.size()), at, reach, [&](int i) {
            return std::pair{d.middle(d.muscles[i].first), d.middle(d.muscles[i].second)};
        });

        if (pressed_ && inField(snap(at))) {
            dragging_ = true;
            dragFrom_ = snap(at);
            dragBone_ = nearBone;
            if (tool_ == Tool::Erase) {
                dragging_ = false;
                // The nearer one; a muscle wins where both are close, because bones are easier to
                // hit.
                if (nearMuscle >= 0)
                    game_.removeMuscle(nearMuscle);
                else if (nearBone >= 0)
                    game_.removeBone(nearBone);
                return;
            }
        }
        for (auto [a, b] : d.muscles)
            draw_->AddLine(screen(d.middle(a)), screen(d.middle(b)), kMuscle, 0.09f * view.scale);
        for (size_t i = 0; i < d.bones.size(); ++i) {
            const auto [a, b] = d.bones[i];
            bone(screen(d.nodes[a]), screen(d.nodes[b]), view.scale, kBone);
            if (tool_ == Tool::Muscle)
                draw_->AddCircleFilled(screen(d.middle(int(i))), 0.1f * view.scale, kMuscle);
        }
        if (dragging_ && tool_ == Tool::Bone) {
            const b2Vec2 to = snap(at);
            const float length = distance(dragFrom_, to);
            const bool fits = inField(to) && length >= Game::kShortest && length <= Game::kLongest;
            bone(screen(dragFrom_), screen(to), view.scale, fade(fits ? kGrass : kSoft, 0.8f));
            if (released_ && fits)
                game_.addBone(dragFrom_, to);
        } else if (dragging_ && dragBone_ >= 0 && dragBone_ < int(d.bones.size())) {
            const bool fits = nearBone >= 0 && nearBone != dragBone_;
            draw_->AddLine(screen(d.middle(dragBone_)), fits ? screen(d.middle(nearBone)) : mouse_,
                           fade(kMuscle, 0.7f), 0.09f * view.scale);
            if (released_ && fits)
                game_.addMuscle(dragBone_, nearBone);
        }
        if (released_)
            dragging_ = false;

        const auto part = std::to_string(Game::kPartCoins) + " coins";
        if (barButton(1, 0, 4, "Bone", part, tool_ == Tool::Bone ? kMain : kButton))
            tool_ = Tool::Bone;
        if (barButton(1, 1, 4, "Muscle", part, tool_ == Tool::Muscle ? kMain : kButton))
            tool_ = Tool::Muscle;
        if (barButton(1, 2, 4, "Erase", "pays back", tool_ == Tool::Erase ? kMain : kButton))
            tool_ = Tool::Erase;
        if (barButton(1, 3, 4, "Clear", "", kButton, !d.bones.empty()))
            game_.clear(), tool_ = Tool::Bone;
        const bool valid = game_.design().valid();
        if (barButton(0, 0, 1, "Train it", valid ? "" : "It needs two joined bones and a muscle",
                      kMain, valid)) {
            game_.toTraining();
            demo_.reset();
        }
    }

    /// The nearest of `count` lines to `at` that is within `reach`, or -1.
    template <class Ends> static int nearest(int count, b2Vec2 at, float reach, Ends ends) {
        int found = -1;
        for (int i = 0; i < count; ++i) {
            const auto [a, b] = ends(i);
            const b2Vec2 along = b2Sub(b, a);
            const float t = std::clamp(
                b2Dot(b2Sub(at, a), along) / std::max(b2Dot(along, along), 1e-6f), 0.f, 1.f);
            const float d = distance(at, b2MulAdd(a, t, along));
            if (d < reach)
                reach = d, found = i;
        }
        return found;
    }

    void train() {
        const auto& trainer = game_.trainer();
        const bool busy = game_.training();
        const int left = game_.attemptsLeft();
        header("Train it, round " + std::to_string(game_.round()),
               busy                                 ? std::to_string(left) + " attempts to go"
               : game_.coins() < Game::kLessonCoins ? "All coins are spent. Ready to race?"
                                                    : "Running first: jumps build on it.");
        if (!demo_ || demoOver())
            startDemo();

        const float floor = barTop(3) - unit_ * 3.5f;
        View view;
        view.scale = std::min(size_.x / 6, (floor - unit_ * 7) / 2.6f);
        view.origin = {size_.x * 0.45f - demo_->runners()[0].creature->centre().x * view.scale,
                       floor};
        ground(view, demo_->course(), barTop(3) - unit_ * 0.5f);
        creature(*demo_->runners()[0].creature, view, kBone, 1);
        text({unit_, unit_ * 4.2f},
             demoSkill_ == Skill::Run ? "The best run so far" : "The best jump so far", kGrass,
             0.9f);

        const auto offer = [&](int i, Skill skill, const char* name) {
            const auto& e = trainer.evolution(skill);
            char note[64] = "not trained yet";
            if (e.attempts() && skill == Skill::Run)
                std::snprintf(note, sizeof note, "%.1f m in 6 s", double(e.bestScore()));
            else if (e.attempts())
                std::snprintf(note, sizeof note, "%.1f m far",
                              double(std::max(e.bestScore(), 0.f)));
            const float half = size_.x / 2,
                        x = half + (i ? 0.5f : -0.5f) * std::min(half, unit_ * 16);
            text({x, barTop(3)},
                 std::string(name) + ": " + std::to_string(game_.lessons(skill)) +
                     (game_.lessons(skill) == 1 ? " lesson" : " lessons"),
                 kInk, 0.95f, 0.5f);
            text({x, barTop(3) + unit_ * 1.2f}, note, kSoft, 0.85f, 0.5f);
            if (barButton(1, i, 2, i ? "Train jump" : "Train run",
                          std::to_string(Game::kLessonCoins) + " coins", kButton,
                          game_.coins() >= Game::kLessonCoins)) {
                game_.buy(skill);
                demo_.reset();
            }
        };
        offer(0, Skill::Run, "Running");
        offer(1, Skill::Jump, "Jumping");
        if (busy) {
            const float width = size_.x - 2 * unit_, y = unit_ * 5.7f;
            const float done = 1 - float(left % kLesson ? left % kLesson : kLesson) / kLesson;
            draw_->AddRectFilled({unit_, y}, {unit_ + width, y + unit_ * 0.4f}, kOff, unit_ * 0.2f);
            draw_->AddRectFilled({unit_, y}, {unit_ + width * done, y + unit_ * 0.4f}, kGrass,
                                 unit_ * 0.2f);
        }
        if (barButton(0, 0, 2, "Change body", "training starts over", kButton, !busy))
            game_.toBuilding();
        if (barButton(0, 1, 2, "Race!", busy ? "after the training" : "", kMain, !busy)) {
            game_.startRace();
            demo_.reset();
        }
    }

    // The demo shows the best attempt in real time while the training goes on much faster.

    void startDemo() {
        demoSkill_ = game_.training() ? game_.lesson() : demoSkill_;
        Course course{1000, {}};
        if (demoSkill_ == Skill::Jump)
            course.gaps = {{Trainer::kEdge, 1}};
        std::vector<Runner> runner(1);
        runner[0].design = game_.design();
        runner[0].skills = game_.trainer().skills();
        runner[0].takeOff = 0.8f;
        demo_ = std::make_unique<Race>(course, std::move(runner));
    }
    bool demoOver() const { return demo_->time() > (demoSkill_ == Skill::Run ? 300 : 240); }
    void stepDemo() {
        if (game_.phase() == Phase::Train && !demoOver())
            demo_->step();
    }

    void runRace() {
        const auto& race = game_.race();
        const Runner& you = race.runners()[0];
        if (pressed_ || ImGui::IsKeyPressed(ImGuiKey_Space, false))
            game_.jump();

        drawRace(race, size_.y * 0.68f);
        char clock[16];
        std::snprintf(clock, sizeof clock, "%.1f s",
                      double(you.finished ? you.finished : race.time()) * double(kDt));
        text({unit_, unit_ * 0.7f}, clock, kInk, 1.5f);
        text({size_.x / 2, size_.y * 0.68f + unit_ * 4},
             you.finished ? "Finished!"
             : you.wait   ? "Back on your feet..."
                          : "Tap just before a gap to jump",
             kInk, 1.1f, 0.5f);

        // Where everybody is, from the start to the goal.
        const float y = unit_ * 4, from = unit_ * 1.5f, width = size_.x - 3 * unit_,
                    length = race.course().length;
        draw_->AddLine({from, y}, {from + width, y}, kSoil, unit_ * 0.3f);
        for (auto gap : race.course().gaps)
            draw_->AddLine({from + width * gap.from / length, y},
                           {from + width * (gap.from + gap.width) / length, y}, kSky, unit_ * 0.3f);
        for (size_t i = race.runners().size(); i-- > 0;) {
            const ImVec2 at{
                from + width * std::clamp(race.runners()[i].creature->front() / length, 0.f, 1.f),
                y};
            draw_->AddCircleFilled(at, unit_ * (i ? 0.4f : 0.55f),
                                   kRunners[i % std::size(kRunners)]);
        }
    }

    void drawRace(const Race& race, float floor) {
        View view;
        view.scale = std::min(size_.x / 8, (floor - unit_ * 6) / 3);
        const auto& you = *race.runners()[0].creature;
        view.origin = {size_.x * 0.4f - you.centre().x * view.scale, floor};
        ground(view, race.course(), size_.y);
        for (size_t i = race.runners().size(); i-- > 0;) {
            const Runner& r = race.runners()[i];
            const ImU32 colour = kRunners[i % std::size(kRunners)];
            creature(*r.creature, view, colour, i ? 0.55f : 1);
            const b2Vec2 at = r.creature->centre();
            text(view({at.x, std::max(at.y, 0.f) + 1.3f}), r.name, fade(colour, i ? 0.8f : 1),
                 0.85f, 0.5f);
        }
    }

    void result() {
        const auto& race = game_.race();
        static constexpr const char* kPlaces[] = {"You won!", "Second place", "Third place",
                                                  "Fourth place"};
        header(kPlaces[game_.place()],
               "+" + std::to_string(Game::kPrizes[game_.place()]) + " coins for the next round");
        drawRace(race, size_.y * 0.75f);
        const auto order = race.ranking();
        for (size_t i = 0; i < order.size(); ++i) {
            const Runner& r = race.runners()[order[i]];
            const float y = unit_ * (5 + 1.6f * float(i));
            const ImU32 colour = kRunners[order[i] % std::size(kRunners)];
            char time[24];
            if (r.finished)
                std::snprintf(time, sizeof time, "%.1f s", double(r.finished) * double(kDt));
            else
                std::snprintf(time, sizeof time, "got to %d m", int(r.best));
            text({unit_, y}, std::to_string(i + 1) + ".  " + r.name, colour, 1.2f);
            text({std::min(size_.x - unit_, unit_ * 22), y}, time, colour, 1.2f, 1);
        }
        if (barButton(0, 0, 1, "Next round", "wider gaps, better rivals", kMain))
            game_.nextRound();
    }

    static constexpr float kRow = 3.3f; // height of a row of buttons

    Game game_;
    std::unique_ptr<Race> demo_;
    Skill demoSkill_ = Skill::Run;
    float owed_ = 0; // seconds that are not simulated yet

    Tool tool_ = Tool::Bone;
    bool dragging_ = false;
    b2Vec2 dragFrom_{0, 0};
    int dragBone_ = -1;

    rhi::Device* device_ = nullptr;
    ImFont* font_ = nullptr;
    ImDrawList* draw_ = nullptr;
    ImVec2 size_{1, 1}, mouse_{0, 0};
    float unit_ = 16;
    bool pressed_ = false, released_ = false;
};

} // namespace

int main() {
    platform::AppConfig config;
    config.title = "Creature race";
    config.touchIsMouse = true;
    return platform::run(config, std::make_unique<RaceApp>());
}
