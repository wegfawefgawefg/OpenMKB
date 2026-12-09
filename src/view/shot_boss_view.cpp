// Monkey Shot's bosses and DOMs drawn on their skeletons, the boss's shots and tako's head falling to pieces.
// decomp2: shooting_motion.c (sh_boss_draw, sh_dom_draw), shooting_boss.c (sh_kumo_draw_eyes, sh_leo_draw_eye,
// sh_tako_draw_head, sh_tako_draw_arm, sh_leo_draw_glow, sh_boss_draw_shots, sh_boss_chips_*)
#include "view/shot_view.hpp"

#include "math/mtx.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "stage/shot_data.hpp"

#include <algorithm>
#include <cmath>

static constexpr float degrees_to_angle = 182.04445f;
static const Colour lit = {0.5f, 0.5f, 0.5f, 0};

static ModelDraw* add(const ShotView& view, Scene& scene, int index, const Mtx& m) {
    if (index < 0 || index >= view.model_count) {
        return nullptr;
    }
    ModelDraw& draw = scene.models.emplace_back();
    draw.model = view.first + index;
    draw.transform = m;
    draw.sort = Sort::translucent;
    draw.colour = {1, 1, 1, 1};
    return &draw;
}

static void turn_zyx(Mtx& m, Vec3 rot) {
    rotate_z(m, static_cast<int>(degrees_to_angle * rot.z));
    rotate_y(m, static_cast<int>(degrees_to_angle * rot.y));
    rotate_x(m, static_cast<int>(degrees_to_angle * rot.x));
}

static void scaled(Mtx& m, float s) {
    scale(m, {s, s, s});
}

// decomp2: sh_dom_play: the DOM's own motions, by what it does
static void play_dom(BossMotion& motion, const ShotData& data, const char* name, int blend) {
    play_boss_motion(motion, data.dom.motions, name, blend);
    motion.speed = 1;
}

void step_shot_view(ShotView& view, const ShotData& data, const World& world) {
    step_shot_effects(view, world);
    step_shot_apes(view, world);
    const MonkeyShot& shot = world.shot;
    if (!data.dom.okay) {
        return;
    }
    for (std::size_t i = 0; i < shot.targets.size(); ++i) {
        const ShotTarget& target = shot.targets[i];
        BossMotion& motion = view.doms[i];
        if (target.kind != shot_dom) {
            view.dom_on[i] = 0;
            continue;
        }
        if (!view.dom_on[i]) {
            view.dom_on[i] = 1;
            motion = {};
            motion.motion = motion.before = -1;
            play_dom(motion, data, "DOM_KAMAE", 0);
        }
        if (target.flash == 15) {
            play_dom(motion, data, "DOM_JUST_DEAD", 0); // a hit (decomp2: sh_target_shot)
        } else if (target.fire >= 1 && target.prev_fire < 1) {
            play_dom(motion, data, "DOM_SHOT", 0);
        } else if (boss_motion_ended(motion) && motion.motion != ape_name_index(data.dom.motions.names, "DOM_KAMAE")) {
            play_dom(motion, data, "DOM_KAMAE", 15);
        }
        advance_boss_motion(motion);
    }
}

// decomp2: sh_draw_dom, sh_dom_draw: fourteen models on dom.skl; between 114 and 135 seconds its second look
void draw_shot_dom(const ShotView& view, const ShotData& data, const World& world, std::size_t index, const Mtx& place,
                   Colour flash, Scene& scene) {
    if (!data.dom.okay || index >= view.doms.size()) {
        return;
    }
    std::vector<Mtx> bones;
    pose_boss(data.dom, view.doms[index], bones);
    if (bones.empty()) {
        return;
    }
    const bool second = world.shot.ride > 60 * 114 && world.shot.ride < 60 * 135 && !data.dom.parts2.empty();
    for (const ShotSkelPart& p : second ? data.dom.parts2 : data.dom.parts) {
        Mtx m = place;
        scaled(m, 10);
        m = multiply(m, bones[std::min<std::size_t>(p.bone, bones.size() - 1)]);
        scaled(m, 0.1f);
        translate(m, p.pos);
        turn_zyx(m, p.rot);
        if (ModelDraw* draw = add(view, scene, p.model, m)) {
            draw->add = flash;
        }
    }
}

static Mtx camera_turn(const MonkeyShot& shot, Vec3 pos) {
    Mtx m;
    const Vec3 axes[3] = {shot.right, shot.up, shot.ahead * -1.0f};
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            m.m[row][col] = row == 0 ? axes[col].x : row == 1 ? axes[col].y : axes[col].z;
        }
    }
    m.m[0][3] = pos.x;
    m.m[1][3] = pos.y;
    m.m[2][3] = pos.z;
    return m;
}

// decomp2: sh_kumo_draw_eyes: the eyes on the head, blinking when hit, and the mouth's two halves
static void kumo_eyes(const ShotView& view, const ShotBoss& boss, const Mtx& head, Scene& scene) {
    for (const BossPart& part : boss.parts) {
        if (part.model == 0) {
            continue;
        }
        if (ModelDraw* draw = add(view, scene, part.on ? part.model : part.model + 1, multiply(head, part.mtx))) {
            draw->add = part.flash & 1 ? lit : Colour{0, 0, 0, 0};
        }
    }
    const float open = 0.0625f * static_cast<float>(boss.mouth < 0 ? -boss.mouth : boss.mouth);
    Mtx mouth = head;
    translate(mouth, {0, -0.7f, 6});
    Mtx a = mouth;
    translate(a, {open, 0, 0});
    add(view, scene, 109, a);
    turn_z_sc(mouth, 0, -1);
    translate(mouth, {open, 0, 0});
    add(view, scene, 109, mouth);
}

void draw_shot_boss(const ShotView& view, const ShotData& data, const World& world, Scene& scene) {
    const MonkeyShot& shot = world.shot;
    const ShotBoss& boss = shot.boss;
    if (!shot.boss_on || boss.blast >= 10000) {
        draw_boss_shots(view, world, scene);
        return;
    }
    const ShotSkeleton& skeleton = boss_skeleton(data, shot.course);
    std::vector<Mtx> bones;
    pose_boss(skeleton, boss.motion, bones);
    if (bones.empty()) {
        return;
    }
    const auto bone_of = [&](std::size_t b) -> const Mtx& { return bones[std::min(b, bones.size() - 1)]; };
    // the glow before it explodes
    const float glow = boss.state == bst_dead && boss.blast > 0 ? std::min(static_cast<float>(boss.blast) / 90.0f, 1.0f) : 0;
    const Colour bright = {glow, glow, glow, 0};
    if (boss.type == boss_kumo) {
        for (const ShotSkelPart& p : skeleton.parts) {
            Mtx m = boss.place;
            scaled(m, 20);
            m = multiply(m, bone_of(p.bone));
            translate(m, p.pos);
            turn_zyx(m, p.rot);
            if (p.model == 0x6B || p.model == 0x65) {
                turn_y_sc(m, boss.neck.dir.x, boss.neck.dir.z);
            }
            if (p.model == 0x6B) {
                turn_x_sc(m, -boss.head.dir.y, boss.head.dir.z);
            }
            scaled(m, 0.1f);
            if (ModelDraw* draw = add(view, scene, p.model, m)) {
                draw->add = bright;
            }
            if (p.model == 0x6B) {
                kumo_eyes(view, boss, m, scene);
            }
        }
    } else if (boss.type == boss_tako) {
        for (const ShotSkelPart& p : skeleton.parts) {
            Mtx m = boss.place;
            scaled(m, 10);
            translate(m, p.pos);
            turn_zyx(m, p.rot);
            m = multiply(m, bone_of(p.bone));
            scaled(m, 0.1f);
            const int arm = p.bone >= 5 && p.bone <= 147 ? (p.bone - 5) / 18 : -1;
            const int step = p.bone >= 5 ? (p.bone - 5) % 18 : -1;
            if (arm >= 0 && arm < 8 && (step % 3 == 0 || step == 16)) {
                const BossPart& part = boss.parts[static_cast<std::size_t>(arm)];
                if (part.on) {
                    if (ModelDraw* draw = add(view, scene, p.model, m)) {
                        draw->add = part.flash & 1 ? lit : bright;
                    }
                }
                continue;
            }
            if (p.model == 0x37) {
                // decomp2: sh_tako_draw_head: whole, or its pieces flying off
                const Colour head = boss.parts[boss.arm].flash & 1 ? lit : bright;
                if (boss.head_state == 0) {
                    if (ModelDraw* draw = add(view, scene, 0x37, m)) {
                        draw->add = head;
                    }
                } else if (boss.head_state <= 2) {
                    const float t = boss.head_state == 2 ? static_cast<float>(boss.head_timer) : 0;
                    for (int piece = 0x6A; piece <= 0xB8; ++piece) {
                        const ShotSphere sphere = static_cast<std::size_t>(piece) < data.spheres[1].size()
                                                      ? data.spheres[1][static_cast<std::size_t>(piece)]
                                                      : ShotSphere{{0, 0, 0}, 1};
                        // decomp2: sh_tako_head_break: out from the middle, slowing, falling
                        const float out = t > 0 ? 0.1f * (1 - std::pow(0.95f, t)) / 0.05f : 0;
                        Mtx pm = m;
                        translate(pm, sphere.centre);
                        const int turn = boss.head_state == 1 ? 0x100 : 0x100 + static_cast<int>(t) * ((piece * 97) % 0x400 - 0x200);
                        rotate_y(pm, turn);
                        rotate_x(pm, turn);
                        translate(pm, sphere.centre * (out - 1) + Vec3{0, 0.0027222224f * t * t * 0.5f, 0});
                        if (ModelDraw* draw = add(view, scene, piece, pm)) {
                            draw->add = head;
                        }
                    }
                }
                continue;
            }
            if (p.model == 0x34 && !boss.face_shown) {
                continue;
            }
            if (ModelDraw* draw = add(view, scene, p.model, m)) {
                draw->add = bright;
            }
        }
    } else {
        int eye = 0;
        Mtx last = boss.place;
        const bool low = leo_eyes_state(boss) == 1;
        for (const ShotSkelPart& p : skeleton.parts) {
            Mtx m = boss.place;
            scaled(m, 20);
            translate(m, p.pos);
            turn_zyx(m, p.rot);
            m = multiply(m, bone_of(p.bone));
            scaled(m, 0.1f);
            last = m;
            if (p.model == 0x4B) {
                // decomp2: sh_leo_draw_eye: the mane on each eye, coloured by its lives
                const BossPart& part = boss.parts[static_cast<std::size_t>(std::min(eye++, 8))];
                if (!part.on && !part.state) {
                    continue;
                }
                Mtx em = m;
                if (part.scale < 0.9999999f) {
                    scaled(em, part.scale);
                }
                const Colour tint = part.state == 1   ? Colour{1, 0.1f, 0, 1}
                                    : part.state == 2 ? Colour{1, 0.3f, 0, 1}
                                    : part.state == 3 ? Colour{1, 0.6f, 0, 1}
                                                      : Colour{1, 1, 1, 1};
                if (ModelDraw* draw = add(view, scene, boss.eye_model, em)) {
                    draw->colour = tint;
                    draw->add = part.flash & 1 ? lit : bright;
                }
                add(view, scene, boss.eye_model2, em);
                continue;
            }
            if (ModelDraw* draw = add(view, scene, low && p.model == 0x42 ? 0x8F : p.model, m)) {
                draw->add = bright;
            }
        }
        // decomp2: sh_leo_draw_glow
        translate(last, {1.7583f, 0, 0});
        turn_y_sc(last, 1, 0);
        scaled(last, boss.glow);
        add(view, scene, 74, last);
    }
    draw_boss_shots(view, world, scene);
}

// decomp2: sh_boss_draw_shots: each turning as it flies; leo's bubbles in the world
void draw_boss_shots(const ShotView& view, const World& world, Scene& scene) {
    const MonkeyShot& shot = world.shot;
    for (const BossShot& s : shot.boss.shots) {
        if (!s.on) {
            continue;
        }
        Mtx m;
        if (s.kind == 0) {
            m = multiply(camera_turn(shot, shot_to_world(shot, s.pos)), to_mtx(s.quat));
        } else {
            m = translation(s.pos);
        }
        rotate_z(m, s.rot);
        scaled(m, s.scale);
        add(view, scene, s.model, m);
    }
}
