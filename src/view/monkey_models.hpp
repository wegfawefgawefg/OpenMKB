#pragma once
// The monkeys' models, on the graphics card, and drawing them.
#include "render/frame.hpp"
#include "view/monkey.hpp"

#include <string>

struct Disc;
struct ModelSet;
struct Renderer;

inline constexpr int monkey_details = 4; // 0 the finest, 3 for a long way off
inline constexpr int shirt_colours = 4;

// heads for the expressions, each at a few steps from the plain face to the whole expression
enum class Expression : std::uint8_t { smile, angry, upset, afraid };
inline constexpr int expression_count = 4;
inline constexpr int face_steps = 8;

// a monkey's models from one of its two files: details 0 and 1 are in the near one, 2 and 3 in the
// far one
struct MonkeyFile {
    ModelId first = -1; // the file's model 0
    int model_count = 0;
    std::vector<int>
        coloured; // the models a shirt colour changes: copies of them follow the file's
};

struct MonkeyModels {
    MonkeyFile files[monkey_count][2]; // near, far
    ModelId faces = -1;                // face_model finds one
};

// where a face that moves is among MonkeyModels::faces
int face_model(bool far, Monkey monkey, Expression expression, int step, int shirt);

// the files as plain models, ready to upload: the shirts' copies added
bool load_monkey_file(const Disc& disc, Monkey monkey, bool far, ModelSet& set, MonkeyFile& file,
                      std::string& error);
bool load_monkey_faces(const Disc& disc, ModelSet& set, std::string& error);
bool load_monkey_models(const Disc& disc, Renderer& renderer, MonkeyModels& out,
                        std::string& error);

struct MonkeyLook {
    Vec3 ball_pos;
    float size = 1; // its ball's, 1 the usual
    int shirt = 0;
    int detail = 0;
    float opacity = 1;
    std::uint32_t tick = 0; // the world's
    Colour tint = {};           // multiplies it: an invader's red
    Colour glow = {0, 0, 0, 0}; // then added
    ModelId held = -1; // in the right hand, at held_at from it (golf's club)
    Mtx held_at;
};

// `part` of the way from the last step to this one
void draw_monkey(const MonkeyModels& models, const MotionSet& set, const MonkeyView& view,
                 const MonkeyLook& look, float part, Scene& scene);

// which models make up a monkey
enum class PartKind : std::uint8_t {
    still,
    head,
    eyes,
    hair,
    left_hand,
    right_hand,
    left_ear,
    right_ear
};

struct BodyPart {
    PartKind kind;
    int model;
    int bone;
    Vec3 place; // on the bone
};

struct MonkeyBody {
    int model;
    int part_count;
    BodyPart parts[7];
};
extern const MonkeyBody monkey_bodies[monkey_count][monkey_details]; // monkey_parts.cpp
