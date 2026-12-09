// The first launch: the game needs the player's two disc images and can't find them. There are no
// pictures or fonts without a disc, so this is SDL's plain 8x8 letters drawn into one texture.
#include "disc_screen.hpp"

#include "discs_open.hpp"
#include "state.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

struct DiscScreen {
    std::string path[2];
    fs::path folder;
    std::vector<fs::path> entries; // of the folder: "..", folders, images
    std::string note;
    int cursor = 0;
    int first = 0;
    bool changed = true; // draw it again
};

static constexpr int lines_shown = 16, line_pixels = 16, list_top = 152;
static constexpr float blue_corner[4] = {0.99f, 0.99f, 1, 1}; // of the picture: nothing but its blue

static bool is_image(const fs::path& path) {
    const std::string ext = path.extension().string();
    return ext == ".iso" || ext == ".gcm" || ext == ".rvz" || ext == ".ISO";
}

static void read_folder(DiscScreen& screen, const fs::path& folder) {
    screen.folder = folder;
    screen.entries = {".."};
    screen.cursor = screen.first = 0;
    screen.changed = true;
    std::error_code ignore;
    std::vector<fs::path> folders, files;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, ignore)) {
        if (entry.path().filename().string().starts_with(".")) {
            continue;
        }
        if (entry.is_directory(ignore)) {
            folders.push_back(entry.path());
        } else if (is_image(entry.path())) {
            files.push_back(entry.path());
        }
    }
    std::sort(folders.begin(), folders.end());
    std::sort(files.begin(), files.end());
    screen.entries.insert(screen.entries.end(), files.begin(), files.end());
    screen.entries.insert(screen.entries.end(), folders.begin(), folders.end());
}

static void take_file(DiscScreen& screen, const std::string& path) {
    Disc probe;
    std::string why;
    screen.changed = true;
    if (!disc_open(probe, path, why)) {
        screen.note = why;
        return;
    }
    const char game = probe.id.size() >= 3 && probe.id.starts_with("GM") ? probe.id[2] : 0;
    if (game != 'B' && game != '2') {
        screen.note = "That is another game.";
        return;
    }
    screen.path[game == 'B' ? 0 : 1] = path;
    screen.note = game == 'B' ? "Found Super Monkey Ball." : "Found Super Monkey Ball 2.";
}

static void take_entry(DiscScreen& screen) {
    const fs::path entry = screen.entries[static_cast<std::size_t>(screen.cursor)];
    std::error_code ignore;
    if (entry == "..") {
        read_folder(screen, screen.folder.parent_path());
    } else if (fs::is_directory(entry, ignore)) {
        read_folder(screen, entry);
    } else {
        take_file(screen, entry.string());
    }
}

static void use_input(DiscScreen& screen, const UiInput& in) {
    const int count = static_cast<int>(screen.entries.size());
    const int before = screen.cursor;
    screen.cursor = std::clamp(screen.cursor + in.down - in.up - static_cast<int>(in.wheel), 0, count - 1);
    const int line = static_cast<int>(in.mouse_y - list_top) / line_pixels;
    const bool over = in.mouse_y >= list_top && line < lines_shown && screen.first + line < count;
    if (over && in.mouse_moved) {
        screen.cursor = screen.first + line;
    }
    screen.first = std::clamp(screen.first, std::max(screen.cursor - lines_shown + 1, 0), screen.cursor);
    screen.changed = screen.changed || screen.cursor != before;
    if (in.accept || (over && in.clicked)) {
        take_entry(screen);
    } else if (in.back && !in.escape) {
        read_folder(screen, screen.folder.parent_path());
    }
}

// the whole screen as a picture
static Texture draw_screen(const DiscScreen& screen) {
    Texture picture;
    SDL_Surface* surface = SDL_CreateSurface(640, 480, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* pen = surface ? SDL_CreateSoftwareRenderer(surface) : nullptr;
    if (!pen) {
        SDL_DestroySurface(surface);
        return picture;
    }
    const auto print = [&](float x, float y, const std::string& text, int r, int g, int b) {
        SDL_SetRenderDrawColor(pen, static_cast<Uint8>(r), static_cast<Uint8>(g), static_cast<Uint8>(b), 255);
        SDL_RenderDebugText(pen, x, y, text.c_str());
    };
    SDL_SetRenderDrawColor(pen, 24, 60, 110, 255);
    SDL_RenderClear(pen);
    SDL_SetRenderScale(pen, 2, 2);
    print(16, 10, "Where are your discs?", 255, 255, 80);
    SDL_SetRenderScale(pen, 1, 1);
    print(32, 52, "OpenMKB plays from your own disc images of both games (.iso, .gcm or .rvz).", 255, 255, 255);
    print(32, 66, "Pick them here, or drop them on the window.", 255, 255, 255);
    static const char* const names[2] = {"Super Monkey Ball  ", "Super Monkey Ball 2"};
    for (int i = 0; i < 2; ++i) {
        const bool found = !screen.path[i].empty();
        const std::string file = found ? fs::path(screen.path[i]).filename().string() : "not found yet";
        print(32, 88 + static_cast<float>(i) * 14, std::string(names[i]) + "   " + file, found ? 120 : 255,
              found ? 255 : 150, found ? 120 : 120);
    }
    print(32, 118, screen.note, 255, 255, 80);
    print(32, 136, screen.folder.string(), 160, 190, 230);
    for (int i = 0; i < lines_shown && screen.first + i < static_cast<int>(screen.entries.size()); ++i) {
        const int index = screen.first + i;
        const fs::path& entry = screen.entries[static_cast<std::size_t>(index)];
        const auto y = static_cast<float>(list_top + i * line_pixels);
        const bool image = is_image(entry);
        if (index == screen.cursor) {
            SDL_SetRenderDrawColor(pen, 60, 110, 180, 255);
            const SDL_FRect bar = {28, y, 584, line_pixels};
            SDL_RenderFillRect(pen, &bar);
        }
        print(36, y + 4, entry.filename().string() + (image ? "" : "/"), 255, 255, image ? 80 : 255);
    }
    SDL_RenderPresent(pen);
    picture.width = 640;
    picture.height = 480;
    const auto* pixels = static_cast<const std::uint8_t*>(surface->pixels);
    for (int y = 0; y < 480; ++y) {
        picture.rgba.insert(picture.rgba.end(), pixels + y * surface->pitch, pixels + y * surface->pitch + 640 * 4);
    }
    SDL_DestroyRenderer(pen);
    SDL_DestroySurface(surface);
    return picture;
}

bool run_disc_screen(State& state) {
    DiscScreen screen;
    const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
    read_folder(screen, home ? fs::path(home) : fs::current_path());
    find_discs(state.settings, screen.path[0], screen.path[1]);
    TextureId texture = no_texture;
    // the UI size, about the middle and never past 100%, as the menus; the mouse is read the same way
    const float zoom = std::min(state.settings.ui_scale, 1.0f);
    state.ui.zoom = zoom;
    while (state.running) {
        renderer_wait_display(state.renderer);
        ui_clear(state.ui);
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT || (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE)) {
                state.running = false;
            } else if (event.type == SDL_EVENT_DROP_FILE) {
                take_file(screen, event.drop.data);
            }
            ui_event(state.ui, event, state.window, state.pixel_width, state.pixel_height);
            input_event(state.devices, event, state.settings);
        }
        SDL_GetWindowSizeInPixels(state.window, &state.pixel_width, &state.pixel_height);
        if (!state.options.script.empty()) {
            state.inputs.pads[0] = script_read(state.script.pads[0]);
        } else {
            input_read(state.devices, state.inputs, state.settings, true, 1.0f / 60);
        }
        ui_pads(state.ui, state.inputs.pads.data(), local_players, 1.0f / 60);
        use_input(screen, state.ui);

        // both there
        if (!screen.path[0].empty() && !screen.path[1].empty()) {
            state.settings.disc1 = screen.path[0];
            state.settings.disc2 = screen.path[1];
            if (discs_open(state.data, state.settings.disc1, state.settings.disc2, screen.note)) {
                settings_save(state.settings);
                break;
            }
            screen.path[0] = screen.path[1] = "";
            screen.changed = true;
        }

        if (screen.changed) {
            if (texture != no_texture) {
                renderer_free_texture(state.renderer, texture);
            }
            texture = renderer_upload_texture(state.renderer, draw_screen(screen));
            screen.changed = false;
        }
        state.frames += 1;
        std::string capture;
        if (state.options.frames > 0 && state.frames >= state.options.frames) {
            state.running = false;
            capture = state.options.capture;
        }
        state.frame.scenes.clear();
        // the whole window in the screen's blue (a corner of its own picture), then the screen
        state.frame.sprites.assign(2, {});
        Sprite& blue = state.frame.sprites[0];
        blue.texture = texture;
        blue.stretch = true;
        blue.width = 640;
        blue.height = 480;
        std::copy(std::begin(blue_corner), std::end(blue_corner), blue.uv);
        Sprite& page = state.frame.sprites[1];
        page.texture = texture;
        page.x = 320 - 320 * zoom;
        page.y = 240 - 240 * zoom;
        page.width = 640 * zoom;
        page.height = 480 * zoom;
        if (!renderer_draw(state.renderer, state.frame, capture)) {
            state.running = false;
        }
    }
    if (texture != no_texture) {
        renderer_free_texture(state.renderer, texture);
    }
    return state.running;
}
