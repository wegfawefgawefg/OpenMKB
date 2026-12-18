#pragma once
// Game 2's Story scenes played: a chapter's scene file, each of its scenes in turn with its stage,
// camera, lights, models and apes, on the view's clock (60 steps a second, drawn between them).
// Each machine plays it by itself. decomp2: author.c, scnplay.c, scnplay_draw.c, story_cutscene.c
#include "render/frame.hpp"
#include "stage/scene_file.hpp"
#include "stage/stage.hpp"
#include "view/ape2.hpp"
#include "view/background.hpp"
#include "view/free_camera.hpp"
#include "view/ball.hpp"
#include "view/stage2_view.hpp"
#include "world/collide.hpp"
#include "world/world.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

struct GameData;
struct Renderer;

// a stage a scene stands on, read once a cutscene
struct CutsceneStage {
    int id = -1;
    std::unique_ptr<Stage> layout;
    Stage2View view;
    std::unique_ptr<World> clock; // its moving parts
};

// a character as a scene loads it: one per character, detail and motion set
struct CutsceneCharacter {
    int chara = -1;
    ApeCharacter files;
};

// an object of the playing scene. decomp2: struct ScnObj
struct CutsceneObject {
    std::uint32_t flags = 0; // 1 on, 2 turned on this step, 4 turned off this step, 8 has been on
    int link = -1;           // the object it goes with (an ape's), in CutsceneScene::objects
    int ape = -1;            // an ape's, in Cutscene::apes
    int character = -1;      // in Cutscene::characters
    int part = 0, textures = 0; // PARTS, TEXTURES: which
    // a rolling ball's turn so far, and where its ape was the step before
    Quat roll = {0, 0, 0, 1}, last_roll = {0, 0, 0, 1};
    Vec3 last_pos = {0, 0, 0};
    // an ape's: the way its head turns to, in its neck's frame, and whether it has come to rest
    // decomp2: Ape unkA0, flags bit 6
    Vec3 look = {0, 0, -1};
    bool look_rest = false;
};

// a letter put in a window. decomp2: struct DialogChar
struct CutsceneLetter {
    std::string glyph;
    int line = 0;
    int colour = 0; // decomp2: dialogColors
    float scale = 1; // pops to 1
};

// a window of a scene's dialog. decomp2: dialog.c struct Dialog, DialogBox, DialogLine
struct CutsceneLine {
    int object = -1;     // the SERIFU object
    int speaker = -1;    // the ape object saying it, -1 none
    // from the file
    int style = 1, at_speaker = 0, x = 320, y = 390, tail = 0, open_mode = 1, close_mode = 1, swings = 0;
    int width = 0, lines = 3;
    float wide = 1, high = 1;
    float tail_reach = 0; // how far the tail may reach out of the window
    std::string text;    // the line, marks and all
    // as it plays
    std::size_t next = 0; // in text
    int timer = 0;
    float time = 0, next_time = 0;
    int left = 0;         // letters before the next mark
    int line = 0, colour = 0, pop = 0;
    float scroll = 0;
    int top_line = 0;
    bool open = true;
    float scale_x = 0, scale_y = 0, scale2 = 0;
    std::vector<CutsceneLetter> letters;
    // where the speaker's head is on the 640x480 screen, if it is in front. decomp2: dialog_speaker_screen_pos
    bool head_seen = false;
    float head_x = 320, head_y = 240;
    // the window on the screen. decomp2: DialogBox pos, target, tailPos, angle; Dialog swing
    float box_width = 0; // the text's, measured where it is drawn, when the line has none
    Vec3 pos = {320, 240, 0}, target = {320, 240, 0}, tail_tip = {0, 0, 0};
    bool tail_shown = false;
    int angle = 0, swing = 0; // 65536 a turn
};

// a point a splash comes from: a joint of the ape (or the model itself, -1). decomp2: SplashSrc
struct SplashSource {
    int joint = -1;
    Vec3 offset = {0, 0, 0};
    float size = 1;
    Vec3 pos = {0, 0, 0}, last_pos = {0, 0, 0}, vel = {0, 0, 0}, last_vel = {0, 0, 0};
    float owed = 0.99f; // splashes not made yet
    int breath = 0;     // bubbles: 0 a trail as it moves, 1 breaths as the mouth opens. decomp2: BubbleSrc
    float last_open = 0;
};

// a soft effect going. decomp2: scnplay_fx.c struct SoftFx (and its kinds' work)
// COREBREAK's: a piece of the broken core, a spark a shard leaves, a shard orbiting the core.
// decomp2: CorePiece, CoreSpark, CoreShard; the last step's place kept to draw between steps
struct CorePiece {
    bool active = false;
    int state = 0, timer = 0; // 1 waiting, 2 counting down, 0 flying
    Vec3 pos = {0, 0, 0}, vel = {0, 0, 0}, dir = {0, 0, 0};
    int rot[3] = {0, 0, 0};
    Vec3 spin = {0, 0, 0};
    PlaceModel model;
    Vec3 last_pos = {0, 0, 0};
    int last_rot[3] = {0, 0, 0};
};
struct CoreSpark {
    Vec3 pos = {0, 0, 0};
    int rot_x = 0, rot_y = 0;
    int life = 0;
    float size = 0, alpha = 0, last_alpha = 0;
};
struct CoreShard {
    bool active = false;
    Vec3 pos = {0, 0, 0}, jitter = {0, 0, 0};
    Vec3 turn = {0, 0, 0}, turn_speed = {0, 0, 0}; // x and y: its angles round the core
    int rot_x = 0, rot_y = 0;
    int timer = 0; // it splits in two when this runs out
    float size = 0, owed = 0;
    Vec3 last_pos = {0, 0, 0};
};
struct CoreBreak {
    int state = 0, timer = 0;
    std::vector<CorePiece> pieces;
    std::vector<CoreSpark> sparks;
    std::vector<CoreShard> shards;
    int next_spark = 0, next_shard = 0;
};

// LENSFLARE's: how much each of its 20 spots around the light is seen, and how much the background's
// flare (decomp2: lens_flare.c) shows. decomp2: FxLensFlare, lensFlareOpacity
inline constexpr int lens_spots = 20;
struct LensFlare {
    PlaceModel model;
    std::array<float, lens_spots> seen{}, last_seen{};
    float shown = 0, last_shown = 0;
};

struct CutsceneFx {
    int kind = 0;    // decomp2: softFxNames
    int owner = -1;  // the SOFTFX object that started it
    int target = -1; // the ape or model object it goes with, -1 none
    // a flying ball's trail. decomp2: FxBallFly
    int frames = 0;
    float trail = 0;
    int turn[3] = {0, 0, 0}, turn_step[3] = {0, 0, 0};
    Vec3 last_point = {0, 0, 0}, last_delta = {0, 0, 0};
    // a splash's water: a point on it and its way up. decomp2: FxSplash
    Vec3 surface = {0, 0, 0}, normal = {0, 1, 0};
    std::vector<SplashSource> sources;
    // the shared emitter's: where its object is and how it moved. decomp2: FxEmitter
    bool started = false, from_centre = false;
    int state = 0, timer = 0;
    Vec3 pos = {0, 0, 0}, vel = {0, 0, 0}, last_pos = {0, 0, 0}, last_vel = {0, 0, 0};
    float ramp = 0; // decomp2: unk98
    // a light gun's: its barrel's way, the beams' size, its models (the gun, or the shots' beam
    // and glow). decomp2: FxLGun, FxLGunShot
    Vec3 aim = {1, 0, 0}, last_aim = {1, 0, 0};
    float size = 0, last_ramp = 0;
    ModelId model = -1, light = -1;
    CoreBreak core; // COREBREAK's
    Vec3 tint = {0, 0, 0}, last_tint = {0, 0, 0}; // PHOTOGRAPH's, 0-255
    LensFlare lens;
    float bend[2][2] = {{0, 0}, {0, 0}}; // WATER_FILTER's rows through its noise
};

// the shared ET_COLISTAR_PARTICLE in the scenes' pool: a star flung off. Past the ET_TMP numbers
inline constexpr int colistar_particle = 100;

// a particle of the scenes' own kinds. decomp2: effect.c struct Effect with scnplay_effect.c's
// ET_TMP001-029; the last step's place, size, turn and strength kept to draw between steps
struct CutsceneParticle {
    int type = 0;  // the ET_TMP number
    int timer = 0; // it goes at 0
    ModelId model = -1;
    Vec3 pos = {0, 0, 0}, vel = {0, 0, 0};
    Vec3 tint = {0, 0, 0};     // decomp2: unk18, unk1C, unk20
    Vec3 scale = {0, 0, 0};
    Vec3 surface = {0, 0, 0};  // decomp2: unk64
    Vec3 normal = {0, 0, 0};   // decomp2: unk70
    Vec3 grow = {0, 0, 0};     // decomp2: unk88
    Vec3 grow_speed = {0, 0, 0}; // decomp2: unk94
    int rot[3] = {0, 0, 0};    // 65536 a turn
    int spin = 0;              // decomp2: unk56
    int spin_x = 0, spin_y = 0; // decomp2: unk52, unk54
    int bound_to = -1;          // the SOFTFX object whose end ends it, -1 none. decomp2: effectUid
    float strength = 0;        // decomp2: colorFactor
    int follow = -1, joint = 0; // the ape object it sticks to, and where (decomp2: model, playerId)
    bool seen = false;          // drawn last time. decomp2: unkA4
    int star_turn = 0;          // ET_TMP014's star squashed this way. decomp2: unkA4
    int countdown = 0;          // decomp2: u_otherTimer
    int state = 0;              // decomp2: Effect.state
    Vec3 centre = {0, 0, 0};    // its model's ball: decomp2 boundSphereCenter, boundSphereRadius
    float radius = 0;
    Vec3 last_pos = {0, 0, 0}, last_scale = {0, 0, 0};
    int last_rot[3] = {0, 0, 0};
    float last_strength = 0;
};

// a spark a flying ball leaves. decomp2: effect.c struct Effect as ET_TMP003 has it
struct CutsceneSpark {
    Vec3 pos = {0, 0, 0}, last = {0, 0, 0}, vel = {0, 0, 0};
    Colour colour;
    float size = 0, size_to = 0;
    int timer = 0, period = 10;
};

// a music cue of the chapter. decomp2: scene_sound.c struct SceneBgm
struct CutsceneMusic {
    int track, scene, frame, type; // type 0 start, 1 stop, 2 start held, 3 go on
};

struct Cutscene {
    int playing = -1;  // the cutscene shown (World::cutscene's numbers, course2.hpp), -1 none
    int chapter = -1;  // the file read
    SceneFile file;
    std::vector<std::uint8_t> dialog; // dlg/<chapter>_e.bin
    int first = 0, last = -1; // its scenes in the file, from 0
    bool white = false;       // an ending: it fades out to white, Start over 60. decomp2: author_ending_tick
    bool song_started = false; // a scene's song has started (an ending quiets the course's till then)
    int scene = 0;     // of the file, from 0
    int frame = 0;     // of the scene. decomp2: ScnState.frame
    bool started = false;
    bool ended = false; // past its last scene
    float pending = 0;  // of a step, not taken yet
    float aspect = 4.0f / 3; // the window's width over height, as last drawn
    float tan_half = 0.57735f; // the camera's, half its height over its distance, as last drawn
    std::vector<CutsceneObject> objects; // the scene's, as the file has them
    // the camera. decomp2: ScnState eye, lookAt, fov, rotZ
    Vec3 eye = {10, 10, 10}, look_at = {0, 0, 0};
    std::vector<CutsceneStage> stages;
    int shown_stage = -1; // in stages
    ModelId common_first = -1;
    std::map<std::string, PlaceModel> common; // init/common's models by name
    std::vector<CutsceneCharacter> characters;
    std::vector<Ape> apes; // the scene's, numbered by CutsceneObject::ape
    std::vector<CutsceneLine> lines;
    std::vector<CutsceneMusic> music;  // the chapter's
    std::vector<int> songs;            // what main is to play: a track, or -1 to stop
    // Start: the fade to black over what is left, then done. decomp2: storyCutsceneWork.fadeTimer
    int fade_left = 0, fade_total = 0;
    bool fading = false;
    int age = 0;         // steps since it began, for the fade in
    float shown_at = 0;  // the scene's frame drawn, between steps
    bool done = false;
    bool told = false;  // the leader's scene_done is sent
    int start_at = 0;   // the scene it starts with, for captures (--scene)
    // which lines are swapped for others: Challenge's extra endings (none in Story).
    // decomp2: dialogVariant, scn_dialog_pick_variant
    unsigned variants = 0;
    std::vector<CutsceneFx> effects;     // the newest first
    std::vector<CutsceneSpark> sparks;
    std::vector<CutsceneParticle> particles;
    ModelId effect_first = -1;           // init/efcmdl's models. decomp2: efcmdlGma
    std::vector<PlaceModel> effect_models; // and where each one's middle is, and its size
    std::uint32_t luck = 1;              // the effects' dice
    // the camera at the step before and this one, for what of the world follows the eyes
    Mtx step_from = {}, step_to = {};
};

// what follows the camera: the 3D, put first in the frame; `wanted` the cutscene now (course2.hpp), -1 none
// (the cutscene's files and stages go). Steps the scene by `seconds`. The free camera, when on, sees it
void draw_cutscene(Cutscene& cutscene, GameData& data, Renderer& renderer, const Ball2Models& balls, int wanted,
                   float seconds, FreeCamera& free, Frame& frame);
void forget_cutscene(Cutscene& cutscene, Renderer& renderer);
// decomp2: author_story_tick: Start fades out over 30 steps (or what is left of the last scene); an
// ending (author_ending_tick) to white over 60
void skip_cutscene(Cutscene& cutscene);
// how far the cutscene's own fade to black has gone, 0-1
float cutscene_fade(const Cutscene& cutscene);
// the scene's fade objects on now: each covers the screen in its colour, by its alpha
std::vector<Colour> cutscene_fade_colours(const Cutscene& cutscene);

// cutscene_apes.cpp: a scene's apes, motions and balls. decomp2: scnplay.c SCNOBJ_APE ..
void start_cutscene_apes(Cutscene& cutscene, const Disc& disc, Renderer& renderer);
void step_cutscene_apes(Cutscene& cutscene);
void draw_cutscene_apes(Cutscene& cutscene, float frame, float part, const Ball2Models& balls, Scene& scene);
void free_cutscene_apes(Cutscene& cutscene, Renderer& renderer);
// cutscene_lines.cpp: SERIFU objects open and close windows; their letters come by the marks
void step_cutscene_lines(Cutscene& cutscene);
// cutscene_fx.cpp: SOFTFX objects' effects, each step after the objects; drawn after the apes.
// `ambient` the background's, `sun` the stage's infinite light (the way it shines)
// `probes` what the last frame's depth probes saw, if anything
void step_cutscene_fx(Cutscene& cutscene, const ProbeAnswers* probes);
void draw_cutscene_fx(const Cutscene& cutscene, Renderer& renderer, float frame, float part, Colour ambient, Vec3 sun,
                      Scene& scene);
// cutscene_splash.cpp and on: the kinds beyond the shadows and trails; false if `kind` isn't theirs
bool start_cutscene_fx2(Cutscene& cutscene, CutsceneFx& fx, float frame);
void step_cutscene_fx2(Cutscene& cutscene, CutsceneFx& fx, float frame);
// cutscene_bubbles.cpp: FACEBUBBLE, FOOTBUBBLE, SCREWBUBBLE; false if `kind` isn't theirs
bool start_cutscene_bubbles(Cutscene& cutscene, CutsceneFx& fx);
bool step_cutscene_bubbles(Cutscene& cutscene, CutsceneFx& fx, float frame);
// cutscene_lgun.cpp: LGUN and LGUN_BULLET; false if `kind` isn't theirs
bool start_cutscene_gun(Cutscene& cutscene, CutsceneFx& fx, float frame);
bool step_cutscene_gun(Cutscene& cutscene, CutsceneFx& fx, float frame);
void draw_cutscene_guns(const Cutscene& cutscene, float frame, float part, Scene& scene);
// cutscene_emitter.cpp: the shared emitter's kinds (BOMBODY .. SBEAM_EFC). decomp2: fn_1_1461B0
bool is_emitter_fx(int kind);
void start_emitter_fx(Cutscene& cutscene, CutsceneFx& fx, float frame);
void step_emitter_fx(Cutscene& cutscene, CutsceneFx& fx, float frame);
// cutscene_emitter2.cpp: the explosions' and the rest of the emitter's kinds
void step_emitter_fx2(Cutscene& cutscene, CutsceneFx& fx, float frame);
// the size of what an emitter follows: its ape's, else its object's
float cutscene_emitter_size(const Cutscene& cutscene, const CutsceneFx& fx, float frame);
// cutscene_particles.cpp: the scenes' particles. decomp2: scnplay_effect.c
void add_cutscene_particle(Cutscene& cutscene, const CutsceneParticle& particle);
void step_cutscene_particles(Cutscene& cutscene);
void draw_cutscene_particles(const Cutscene& cutscene, Renderer& renderer, float part, Scene& scene);
// a particle as drawn: between its steps
struct CutsceneShown {
    Vec3 pos, scale;
    int rot[3];
    float strength;
};
// decomp2: fn_1_16BEC0: a square of half-size `r` at `place` (the view's space), a colour per corner
// (0-255), the picture's red alone as its alpha (GX_TEV_SWAP1), blended over; or added, the picture's
// colour times the corners'
void add_cutscene_square(Scene& scene, const Mtx& place, float r, TextureId texture, const float colours[4][4],
                         bool adds);
// a model put in the view's space (`in_view` from the model to the camera's), drawn writing no depth
ModelDraw& add_view_model(Scene& scene, ModelId model, const Mtx& in_view);
// cutscene_particles2.cpp: the types beyond the first file's; false when it is gone
void start_cutscene_particle2(Cutscene& cutscene, CutsceneParticle& particle);
bool step_cutscene_particle2(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added);
void draw_cutscene_particle2(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                             Renderer& renderer, Scene& scene);
// cutscene_particles3.cpp: the broken pieces, the burner, bananas, the wet and dry smoke and the
// charges' sparks; false when it is gone
void start_cutscene_particle3(Cutscene& cutscene, CutsceneParticle& particle);
bool step_cutscene_particle3(Cutscene& cutscene, CutsceneParticle& particle, std::vector<CutsceneParticle>& added);
void draw_cutscene_particle3(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                             Renderer& renderer, Scene& scene);
// cutscene_emitter3.cpp: the emitter's kinds beyond the explosions (CHARAATTACK .. BANANA_FALL)
void step_emitter_fx3(Cutscene& cutscene, CutsceneFx& fx, float frame);
// decomp2: fn_1_147290: BIGEXP in motion set 2 breaks its model into the stage's BROKEN_ pieces
void break_emitter_model(Cutscene& cutscene, CutsceneFx& fx, float frame);
// cutscene_air.cpp: the winds (WIND, VACUUM_WIND); false if `kind` isn't theirs
bool step_cutscene_air(Cutscene& cutscene, CutsceneFx& fx, float frame);
// cutscene_sweat.cpp: SWEAT and its drops (ET_TMP015); false if `kind` or the type isn't theirs
bool start_cutscene_sweat(Cutscene& cutscene, CutsceneFx& fx);
bool step_cutscene_sweat(Cutscene& cutscene, CutsceneFx& fx, float frame);
bool start_sweat_drop(Cutscene& cutscene, CutsceneParticle& particle);
bool step_sweat_drop(CutsceneParticle& particle);
bool draw_sweat_drop(const Cutscene& cutscene, const CutsceneParticle& particle, const CutsceneShown& shown,
                     Scene& scene);
// cutscene_core.cpp: COREBREAK; false if `kind` isn't its
bool start_cutscene_core(Cutscene& cutscene, CutsceneFx& fx);
bool step_cutscene_core(Cutscene& cutscene, CutsceneFx& fx);
void draw_cutscene_core(const Cutscene& cutscene, const CutsceneFx& fx, float part, Scene& scene);
// cutscene_photo.cpp: PHOTOGRAPH and MONOTONE; false if `kind` isn't theirs
bool start_cutscene_photo(CutsceneFx& fx);
bool step_cutscene_photo(Cutscene& cutscene, CutsceneFx& fx);
void draw_cutscene_photo(const Cutscene& cutscene, const CutsceneFx& fx, float part, Scene& scene);
// cutscene_lens.cpp: LENSFLARE and the background's flare it turns on; false if `kind` isn't its
bool start_cutscene_lens(Cutscene& cutscene, CutsceneFx& fx);
bool step_cutscene_lens(Cutscene& cutscene, CutsceneFx& fx, float frame, const ProbeAnswers* probes);
void draw_cutscene_lens(const Cutscene& cutscene, const CutsceneFx& fx, float frame, float part, Scene& scene);
// cutscene_water.cpp: WATER_FILTER, WATER_FILTER_MILD; false if `kind` isn't theirs
bool start_cutscene_water(Cutscene& cutscene, CutsceneFx& fx);
bool step_cutscene_water(Cutscene& cutscene, CutsceneFx& fx);
void draw_cutscene_water(const Cutscene& cutscene, const Renderer& renderer, float part, Scene& scene);
// a model of init/common by its number, -1 id if none
PlaceModel common_model(const Cutscene& cutscene, int index);
// the stage under a point. decomp2: raycast_stage_down
bool cutscene_floor_under(const Cutscene& cutscene, Vec3 pos, FloorHit& hit);
// the cutscene's dice, as the original's rand() and RAND_FLOAT()
int cutscene_random(Cutscene& cutscene);
float cutscene_random_part(Cutscene& cutscene);
// where an ape object puts its ape at a frame (and its size); false if it has none
bool cutscene_ape_place(const Cutscene& cutscene, int object, float frame, Mtx& place, float* size = nullptr);
// where an object's first joint puts what it moves
Mtx cutscene_joint_place(const Cutscene& cutscene, int object, float frame);
// a model of the scene by name: the stage's, then its background's, then common's
PlaceModel find_scene_model(const Cutscene& cutscene, const std::string& name);
// the scene's def
const SceneDef& cutscene_scene(const Cutscene& cutscene);
