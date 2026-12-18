// A game 2 character's files and models, and drawing an ape. decomp2: new_ape.c (load_ape,
// g_load_mal_files_from_disc, assign_ape_models, g_draw_ape)
#include "disc/disc.hpp"
#include "formats/model.hpp"
#include "math/trig.hpp"
#include "render/renderer.hpp"
#include "view/ape2.hpp"
#include "view/ape2_parts.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cstring>

// the model whose name holds `name`, the longest match first. decomp2: fn_1_10F79C
int ape_model_named(const ApeCharacter& files, const char* name) {
    int best = 0;
    int found = -1;
    const std::size_t length = std::strlen(name);
    for (std::size_t i = 0; i < files.model_names.size(); ++i) {
        const std::string& entry = files.model_names[i];
        if (entry.find(name) == std::string::npos) {
            continue;
        }
        int score = static_cast<int>(length);
        if (entry.size() <= length) {
            ++score; // the original reads the name's end at the match's length
        }
        if (score > best) {
            best = score;
            found = static_cast<int>(i);
        }
    }
    return found;
}

// decomp2: lbl_1_data_6B094 (the fists), and the tails of madh and madnkd
static constexpr const char* fists[] = {"APE_TE_R", "GAL_TE_R", "KID_TE_R", "GOR_TE_R", "MAD_TE_R", "KOB_TE_R",
                                        "YGM_TE_R", "YGW_TE_R", "ODM_TE_R", "ODW_TE_R", "MAD_TE_R", "MAD_TE_R",
                                        "MAD_TE_R", "APE_TE_R", "APE_TE_R", "MAD_TE_R", "KOB_TE_R"};
static bool has_tail(int chara) {
    return chara == 4 || chara == 12;
}

// the high details' face, hands and tail. decomp2: load_ape (the .skl from skl.arc, the .mta files)
static void read_part_skeletons(ApeCharacter& out, const Disc& disc, const std::string& name,
                                const std::vector<std::uint8_t>& hand_mta) {
    std::vector<std::uint8_t> file;
    std::string error;
    if (disc_read(disc, name + "_face.skl", file, error)) {
        load_ape_skeleton(file, out.face_skeleton);
    }
    if (disc_read(disc, name + "_handl.skl", file, error)) {
        load_ape_skeleton(file, out.left_hand_skeleton);
    }
    if (disc_read(disc, name + "_handr.skl", file, error)) {
        load_ape_skeleton(file, out.right_hand_skeleton);
    }
    if (!disc_read(disc, name + "_face.mta", file, error) || !load_ape_motions(file, out.face_motions, error)) {
        out.face_motions = {};
    }
    if (!load_ape_motions(hand_mta, out.hand_motions, error)) {
        out.hand_motions = {};
    }
    out.closed_hand = std::max(ape_name_index(out.hand_motions.names, fists[out.chara]), 0);
    if (has_tail(out.chara)) {
        if (disc_read(disc, "ape/madh_tail.skl", file, error)) {
            load_ape_skeleton(file, out.tail_skeleton);
        }
        if (!disc_read(disc, name + "_tail.mta", file, error) || !load_ape_motions(file, out.tail_motions, error)) {
            out.tail_motions = {};
        }
        out.tail_default = std::max(ape_name_index(out.tail_motions.names, "MAD_TAIL_Default"), 0);
    }
}

// what a state machine's key names: a face, a hand motion, an ear pose. decomp2: g_init_mtas
// (fn_1_1172C8 with fn_1_113AF4, fn_1_113C50, fn_1_113D68)
static void name_keys(ApeCharacter& files, ApeMal& mal) {
    static const char* const faces[] = {"base", "smile", "sob", "dissut", "pistoff", "talk", "smiletalk", "sobtalk", "pistofftalk"};
    for (ApeMalKey& key : mal.keys) {
        const std::string_view name = ape_mal_name(mal, key.value);
        switch (key.slot) {
        case 0:
            key.value = 0;
            for (std::uint32_t i = 0; i < std::size(faces); ++i) {
                if (name == faces[i]) {
                    key.value = i;
                }
            }
            break;
        case 1:
        case 2:
            key.value = static_cast<std::uint32_t>(ape_name_index(files.hands, name) + 1);
            break;
        case 3:
            // Dr. Bad-Boon's tail motion. decomp2: fn_1_113CEC
            key.value = has_tail(files.chara) ? static_cast<std::uint32_t>(ape_name_index(files.tail_motions.names, name) + 1) : 1;
            break;
        default:
            key.value = 1;
            break;
        }
    }
}

static bool read_files(ApeCharacter& out, const Disc& disc, std::string& error) {
    const std::string name = std::string("ape/") + ape_character_names[out.chara];
    const char* scene = ape_scene_names[out.scene];
    std::vector<std::uint8_t> file;
    std::vector<ApeSkeletonDef> skeletons;
    // skel.ska is the same bytes as the one in ape/skl.arc
    if (!disc_read(disc, "ape/skel.ska", file, error) || !load_ape_skeletons(file, skeletons, error) ||
        out.chara >= static_cast<int>(skeletons.size())) {
        return false;
    }
    out.skeleton = skeletons[out.chara];
    if (!disc_read(disc, name + "_" + scene + ".mta", file, error) &&
        !disc_read(disc, name + "_main.mta", file, error)) {
        return false;
    }
    if (!load_ape_motions(file, out.body, error)) {
        return false;
    }
    std::vector<std::uint32_t> offsets;
    if (!disc_read(disc, name + "_hand.mta", file, error) || !read_ape_archive(file, out.hands, offsets, error)) {
        return false;
    }
    if (out.detail < 2) {
        read_part_skeletons(out, disc, name, file);
    }
    if (!disc_read(disc, name + "_common.mal", file, error) || !load_ape_mal(file, out.common, error) ||
        !disc_read(disc, name + "_" + scene + ".mal", file, error) || !load_ape_mal(file, out.own, error)) {
        return false;
    }
    // decomp2: fn_1_115960, fn_1_115094
    for (const ApeMal* mal : {&out.common, &out.own}) {
        for (const ApeMalSub& sub : mal->subs) {
            const int motion = ape_name_index(out.body.names, ape_mal_name(*mal, sub.motion_name));
            out.sub_motion.push_back(motion < 0 ? 0 : motion);
        }
    }
    static const char* const open_hands[] = {"APE", "GAL", "KID", "GOR", "MAD", "KOB", "YGM", "YGW", "ODM",
                                             "ODW", "MAD", "MAD", "MAD", "APE", "APE", "MAD", "KOB"};
    out.open_hand = ape_name_index(out.hands, std::string(open_hands[out.chara]) + "_TE_OPEN_R") + 1;
    name_keys(out, out.common);
    name_keys(out, out.own);
    return true;
}

// decomp2: load_ape_models, assign_ape_models, fn_1_113F64 (the shirts as copies of the body)
static bool read_models(ApeCharacter& out, const Disc& disc, ModelSet& set, bool small, std::string& error) {
    static const char* const details[2][4] = {{"h", "m", "l", "l"}, {"sh", "sm", "sl", "sl"}};
    const std::string name = std::string("ape/") + ape_character_names[out.chara];
    const std::string file = name + "_" + details[small][out.detail];
    std::vector<std::uint8_t> gma, tpl, rep;
    if (!disc_read(disc, file + ".gma", gma, error) || !disc_read(disc, file + ".tpl", tpl, error) ||
        !load_gma(gma, tpl, set, error, 2)) {
        return false;
    }
    for (const Model& model : set.models) {
        out.model_names.push_back(model.name);
    }
    const std::span<const ApePart> parts = ape_parts(out.chara, out.detail);
    for (const ApePart& part : parts) {
        const int model = ape_model_named(out, part.name);
        out.part_models.push_back(model);
        out.rest.push_back(model >= 0 ? set.models[model].rest_inverse : std::vector<Mtx>{});
    }
    static const char* const faces[] = {"FACE", "FACE_SMILE", "FACE_SOB", "FACE_DISSUT", "FACE_PISTOFF",
                                        "FACE", "FACE_SMILE", "FACE_SOB", "FACE_PISTOFF"};
    for (std::size_t i = 0; i < out.face_models.size(); ++i) {
        out.face_models[i] = ape_model_named(out, faces[i]);
    }
    static const char* const eyes[] = {"EYE", "EYE00", "EYE01", "EYE02", "EYE03", "EYE04", "EYE05", "EYE06",
                                       "EYE06", "EYE05", "EYE04", "EYE03", "EYE02", "EYE01", "EYE00"};
    for (std::size_t i = 0; i < out.eye_models.size(); ++i) {
        out.eye_models[i] = ape_model_named(out, eyes[i]);
    }
    out.hand_models = {ape_model_named(out, "HANDL_GHA"), ape_model_named(out, "HANDL_PHA"),
                       ape_model_named(out, "HANDR_GHA"), ape_model_named(out, "HANDR_PHA")};
    // the shirt colours: the body's layers numbered 5 take a picture of %s_rep.tpl
    std::vector<Texture> shirts;
    const int body = parts.empty() ? -1 : out.part_models[3 < parts.size() && parts[3].type == 0 ? 3 : 0];
    if (body >= 0 && disc_read(disc, name + "_rep.tpl", rep, error) && load_tpl(rep, shirts, error)) {
        for (const Texture& picture : shirts) {
            Model copy = set.models[body];
            const int texture = static_cast<int>(set.textures.size());
            set.textures.push_back(picture);
            for (ModelShape& shape : copy.shapes) {
                for (int l = 0; l < shape.layer_count; ++l) {
                    if (shape.layers[l].id == 5) {
                        shape.layers[l].texture = texture;
                    }
                }
            }
            out.shirts.push_back(static_cast<int>(set.models.size()));
            set.models.push_back(copy);
        }
    }
    return true;
}

bool read_ape_character(ApeCharacter& out, ModelSet& set, const Disc& disc, int chara, int scene, int detail,
                        bool small) {
    out = {};
    out.loaded = true;
    out.chara = chara;
    out.scene = scene >= 0 && scene < static_cast<int>(ape_scenes) ? scene : 1;
    out.detail = detail;
    std::string error;
    if (!read_files(out, disc, error) || !read_models(out, disc, set, small, error)) {
        SDL_Log("ape %s: %s", ape_character_names[chara], error.c_str());
        out.first = -1;
        return false;
    }
    return true;
}

void upload_ape_character(ApeCharacter& out, const ModelSet& set, Renderer& renderer) {
    out.first = renderer_upload_models(renderer, set);
}

void load_ape_character(ApeCharacter& out, const Disc& disc, Renderer& renderer, int chara, int scene,
                        int detail, bool small) {
    if (out.loaded) {
        return;
    }
    ModelSet set;
    if (read_ape_character(out, set, disc, chara, scene, detail, small)) {
        upload_ape_character(out, set, renderer);
    }
}

static Mtx between(const Mtx& a, const Mtx& b, float part) {
    Mtx out;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            out.m[row][column] = a.m[row][column] + (b.m[row][column] - a.m[row][column]) * part;
        }
    }
    return out;
}

static Mtx ape_base(const Ape& ape, const Mtx& place) {
    Mtx base = place;
    if (ape.chara <= 3) {
        translate(base, {0, -0.12f, 0});
    }
    return base;
}

Mtx ape_bone_place(const Ape& ape, const Mtx& place, int bone, float part) {
    if (bone < 0 || bone >= static_cast<int>(ape.body.bones.size())) {
        return ape_base(ape, place);
    }
    const Mtx& now = ape.body.bones[bone].mtx;
    const Mtx at = bone < static_cast<int>(ape.last_bones.size()) ? between(ape.last_bones[bone], now, part) : now;
    return multiply(ape_base(ape, place), at);
}

// decomp2: g_draw_ape
// decomp2: draw_ape's part masks
static bool ape_part_shown(const Ape& ape, int type) {
    switch (type) {
    case 10:
        return ape.textures == 0;
    case 11:
    case 12:
    case 13:
        return (ape.textures & (2u << (type - 11))) != 0;
    case 14:
        return (ape.hidden_parts & 2) == 0;
    case 15:
        return (ape.extra_parts & 0x20) != 0;
    case 16:
        return (ape.extra_parts & 0x40) != 0;
    case 17:
        return (ape.hidden_parts & 4) == 0;
    case 18:
        return (ape.hidden_parts & 8) == 0;
    case 19:
        return (ape.hidden_parts & 0x10) == 0;
    case 20:
    case 21:
    case 22:
    case 23:
        return (ape.extra_parts & (2u << (type - 20))) != 0;
    default:
        return true;
    }
}

void draw_ape(const Ape& ape, const ApeCharacter& files, const Mtx& place, float part, Scene& scene) {
    if (!ape.used || files.first < 0 || ape.body.bones.empty()) {
        return;
    }
    std::vector<Mtx> bones;
    for (std::size_t i = 0; i < ape.body.bones.size(); ++i) {
        const Mtx& now = ape.body.bones[i].mtx;
        bones.push_back(i < ape.last_bones.size() ? between(ape.last_bones[i], now, part) : now);
    }
    const Mtx base = ape_base(ape, place);
    const std::span<const ApePart> parts = ape_parts(files.chara, files.detail);
    ModelDraw draw;
    draw.sort = Sort::none;
    for (std::size_t i = 0; i < parts.size() && i < files.part_models.size(); ++i) {
        const ApePart& piece = parts[i];
        int model = files.part_models[i];
        if (model < 0 || !ape_part_shown(ape, piece.type)) {
            continue;
        }
        Mtx m = base;
        if (piece.bone != 0 && piece.bone < static_cast<int>(bones.size())) {
            m = multiply(m, bones[piece.bone]);
        }
        translate(m, piece.place);
        rotate_z(m, degrees(piece.turn.z));
        rotate_y(m, degrees(piece.turn.y));
        rotate_x(m, degrees(piece.turn.x));
        draw.first_bone = -1;
        // the skeleton a skinned part follows: the body's, or at the high details the face's, a hand's
        // or the tail's (the low details draw those rigid)
        const std::vector<ApeBone>* own = nullptr;
        if (piece.bones != nullptr && files.detail < 2) {
            own = piece.type == 1   ? &ape.face_bones.bones
                  : piece.type == 6 ? &ape.hand_bones[0].bones
                  : piece.type == 7 ? &ape.hand_bones[1].bones
                  : piece.type == 8 ? &ape.tail_bones.bones
                                    : nullptr;
        }
        const bool skinned = piece.bones != nullptr &&
                             (own != nullptr ? !own->empty() : piece.type == 0 || files.detail < 2);
        if (skinned) {
            // its vertices follow several bones (-2: a slot no bone fills)
            draw.first_bone = static_cast<int>(scene.bones.size());
            const std::vector<Mtx>& rest = files.rest[i];
            for (int j = 0; piece.bones[j] != -1; ++j) {
                const int b = piece.bones[j];
                Mtx bone = identity();
                if (own != nullptr && b >= 0 && b < static_cast<int>(own->size())) {
                    bone = (*own)[static_cast<std::size_t>(b)].mtx;
                } else if (own == nullptr && b >= 0 && b < static_cast<int>(bones.size())) {
                    bone = bones[static_cast<std::size_t>(b)];
                }
                scene.bones.push_back(j < static_cast<int>(rest.size()) ? multiply(bone, rest[j]) : bone);
            }
            if (piece.type == 0 && ape.shirt > 0 && ape.shirt <= static_cast<int>(files.shirts.size())) {
                model = files.shirts[ape.shirt - 1];
            }
        } else if (piece.type == 1) {
            if (ape.face >= 0 && ape.face < 9 && files.face_models[ape.face] >= 0) {
                model = files.face_models[ape.face];
            }
        } else if (piece.type == 6 || piece.type == 7) {
            const int side = piece.type - 6;
            const ApeSlot& hand = ape.hands[side];
            const bool flat = (static_cast<int>(hand.to) == files.open_hand && (hand.flags & 2)) ||
                              (hand.t > 0.5f && !(hand.flags & 2));
            const int swapped = files.hand_models[side * 2 + (flat ? 1 : 0)];
            if (swapped >= 0) {
                model = swapped;
            }
        } else if (piece.type == 4 || piece.type == 5) {
            rotate_z(m, degrees(ape.ears[piece.type - 4]));
        } else if (piece.type == 3) {
            if (ape.blink > 0 && ape.blink < 15 && files.eye_models[ape.blink] >= 0) {
                model = files.eye_models[ape.blink];
            }
        }
        draw.model = files.first + model;
        draw.transform = m;
        scene.models.push_back(draw);
    }
}
