// "hello": the smallest game that uses the whole pipeline. Game.h has the rules; this file connects
// them to the screen, the mouse and the fingers.
#include "Game.h"

#include "plr/platform/App.h"
#include "plr/rhi/Device.h"
#include "plr/shader/ReloadablePipeline.h"

#include <imgui.h>

#include <array>
#include <filesystem>
#include <vector>

using namespace plr;

namespace {

struct SceneBlock { // std140, as in balls.frag
    glm::vec4 field{0};
    std::array<glm::vec4, hello::Game::kMaxBalls> balls{};
};

class HelloApp final : public platform::App {
public:
    void onInit(rhi::Device& device) override {
        device_ = &device;
        scene_ = device.createBuffer(
            {sizeof(SceneBlock), rhi::BufferUsage::Uniform | rhi::BufferUsage::CopyDst, "scene"});
        layout_ = device.createBindGroupLayout(
            {{{0, rhi::BindingType::UniformBuffer, rhi::ShaderStage::Fragment, false}}});
        rhi::BindGroupDesc group;
        group.layout = layout_.get();
        group.entries = {{0, scene_.get()}};
        group_ = device.createBindGroup(group);
        rhi::RenderPipelineDesc desc;
        desc.bindGroupLayouts = {layout_.get()};
        desc.colorFormats = {rhi::Format::RGBA8Unorm};
        pipeline_ = std::make_unique<shader::ReloadableRenderPipeline>(
            device, GAME_DIR "/shaders/screen.vert", GAME_DIR "/shaders/balls.frag",
            std::vector<std::filesystem::path>{}, desc);
    }

    void onUpdate(float dt, const platform::InputState& input) override {
        // The size in the units of the mouse, which on a sharp screen are not pixels.
        const ImVec2 window = ImGui::GetIO().DisplaySize;
        if (window.x > 0 && window.y > 0) {
            game_.setWidth(window.x / window.y);
            if (input.wasPressed(platform::MouseButton::Left))
                game_.add(glm::vec2(input.mouseX(), input.mouseY()) / window.y);
        }
        game_.update(dt);
        pipeline_->update();
    }

    void onResize(uint32_t, uint32_t height) override { height_ = height; }

    void onRender() override {
        SceneBlock scene;
        const auto& balls = game_.balls();
        scene.field = {game_.width(), float(balls.size()), 1.f / float(std::max(height_, 1u)), 0};
        for (size_t i = 0; i < balls.size(); ++i)
            scene.balls[i] = {balls[i].position, balls[i].radius,
                              glm::fract(float(balls[i].colour) * 0.618f)};
        device_->writeBuffer(*scene_, 0, std::as_bytes(std::span(&scene, 1)));

        auto encoder = device_->createCommandEncoder();
        rhi::RenderPassDesc pass; // a null target is the window
        pass.colorAttachments = {{nullptr, rhi::LoadOp::Clear, {0, 0, 0, 1}}};
        auto rp = encoder->beginRenderPass(pass);
        rp->setPipeline(pipeline_->pipeline());
        rp->setBindGroup(0, *group_);
        rp->draw(3);
        rp->end();
        device_->submit(*encoder);
    }

private:
    hello::Game game_;
    uint32_t height_ = 1;
    rhi::Device* device_ = nullptr;
    std::unique_ptr<rhi::Buffer> scene_;
    std::unique_ptr<rhi::BindGroupLayout> layout_;
    std::unique_ptr<rhi::BindGroup> group_;
    std::unique_ptr<shader::ReloadableRenderPipeline> pipeline_;
};

} // namespace

int main() {
    platform::AppConfig config;
    config.title = "Hello";
    return platform::run(config, std::make_unique<HelloApp>());
}
