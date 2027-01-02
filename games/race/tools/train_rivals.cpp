// Trains the computer's creatures and writes what they learned to Rivals.h. Run it again after any
// change of the physics, the network, the training or the rivals:
//   build/desktop-release/race_rivals games/race/Rivals.h
#include "../Designs.h"

#include <cstdio>

using namespace race;

int main(int argc, char** argv) {
    FILE* out = argc > 1 ? std::fopen(argv[1], "w") : stdout;
    if (!out)
        return 1;
    std::fprintf(out, "#pragma once\n// Written by tools/train_rivals.cpp: for every round and "
                      "rival the weights of running and jumping.\n\n"
                      "#include <cstdint>\n\nnamespace race {\n\n// clang-format off\ninline "
                      "constexpr int16_t kRivalWeights[] = {");
    std::vector<std::unique_ptr<Trainer>> trainers;
    for (const auto& r : rivals())
        trainers.push_back(newRival(r.design));
    int column = 0;
    for (int round = 1; round <= kRivalRounds; ++round)
        for (size_t i = 0; i < trainers.size(); ++i) {
            learn(*trainers[i], round);
            std::fprintf(stderr, "round %d, %s: runs %.1f m, jumps %.1f m\n", round,
                         rivals()[i].name, double(trainers[i]->evolution(Skill::Run).bestScore()),
                         double(trainers[i]->evolution(Skill::Jump).bestScore()));
            for (const auto& skill : trainers[i]->skills())
                for (float w : skill)
                    std::fprintf(out, "%s%d,", column++ % 20 ? "" : "\n",
                                 int(std::clamp(std::round(w * kWeightScale), -32767.f, 32767.f)));
        }
    std::fprintf(out, "\n};\n// clang-format on\n\n} // namespace race\n");
    return out == stdout ? 0 : std::fclose(out);
}
