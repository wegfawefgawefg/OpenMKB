// Monkey Soccer's goal net. decomp2: mini_futsal.c futsal_net_init, futsal_net_reset, futsal_net_main
#include "view/soccer_net.hpp"

#include "formats/model.hpp"
#include "math/mtx.hpp"
#include "render/renderer.hpp"
#include "view/draw.hpp"
#include "world/world.hpp"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <utility>

static constexpr int net_model = 6;            // m_fut2.gma's NET_vtx
static constexpr float net_gravity = 0.006787392f;

static float squared(Vec3 a, Vec3 b) {
    const Vec3 d = a - b;
    return d.x * d.x + d.y * d.y + d.z * d.z;
}

// a frame of the net: gravity, the links pulled back to length, and the ball pushing it out.
// decomp2: futsal_net_main (its test of the state is the caller's)
static void run_net(SoccerNet& net, bool live, Vec3 ball) {
    for (SoccerNetPoint& point : net.points) {
        if (!point.fixed) {
            point.prev = point.pos;
            point.pos.y = std::max(point.pos.y + point.vel.y - 0.5f * net_gravity, 0.01f);
            point.vel.y -= net_gravity;
        }
    }
    for (const SoccerNetLink& link : net.links) {
        SoccerNetPoint& a = net.points[link.a];
        SoccerNetPoint& b = net.points[link.b];
        Vec3 d = a.pos - b.pos;
        const float squared_length = d.x * d.x + d.y * d.y + d.z * d.z;
        if (squared_length - 0.0001f <= link.len * link.len) {
            continue;
        }
        const float length = std::sqrt(squared_length);
        d = d * ((length - link.len) / length);
        const float total = 1 / (a.weight + b.weight);
        a.pos = a.pos - d * (a.weight * total);
        b.pos = b.pos + d * (b.weight * total);
    }
    // the ball, as if it were in the goal at x +
    const float x = ball.x > 0 ? ball.x : -ball.x;
    const float z = ball.x > 0 ? ball.z : -ball.z;
    const float y = ball.y;
    if (live && x > 15.75f) {
        if (net.max_x - 0.25f < x) {
            for (SoccerNetPoint& point : net.points) {
                const float dy = point.pos.y - y, dz = point.pos.z - z;
                const float dist_sq = dy * dy + dz * dz;
                if (point.fixed || !(point.side & 1) || dist_sq >= 6.25f) {
                    continue;
                }
                const float dist = std::sqrt(dist_sq) - 0.25f;
                float out = 0.25f + x;
                if (dist >= 0) {
                    const float t = 1 - 0.44444445f * dist;
                    out = std::max(net.max_x + t * (0.25f + x - net.max_x), x + 0.25f * t);
                }
                point.pos.x = std::max(point.pos.x, out);
            }
        }
        for (SoccerNetPoint& point : net.points) {
            const float dy = point.pos.y - y, dx = point.pos.x - x;
            const bool near = dy * dy + dx * dx < 2.5f;
            if (net.max_z - 0.25f < z && (point.side & 4) && near) {
                point.pos.z = 0.25f + z;
            }
            if (0.25f + net.min_z > z && (point.side & 8) && near) {
                point.pos.z = z - 0.25f;
            }
        }
    }
    for (SoccerNetPoint& point : net.points) {
        point.vel = point.pos - point.prev;
    }
}

// decomp2: futsal_net_reset
static void reset_net(SoccerNet& net) {
    for (SoccerNetPoint& point : net.points) {
        point.pos = point.prev = point.rest;
        point.vel = {0, 0, 0};
    }
}

// the grid's points, by side and then row and column (bubble sorts, as the original)
static void sort_points(std::vector<SoccerNetPoint>& points) {
    const int count = static_cast<int>(points.size());
    const auto sort = [&](auto out_of_order) {
        for (int i = 0; i < count; ++i) {
            for (int j = 0; j < count - 1; ++j) {
                if (out_of_order(points[j], points[j + 1])) {
                    std::swap(points[j], points[j + 1]);
                }
            }
        }
    };
    sort([](const SoccerNetPoint& a, const SoccerNetPoint& b) { return a.side > b.side; });
    const auto by = [](float da, bool then) { return da > 0.0001f || (std::fabs(da) < 0.0001f && then); };
    sort([&](const SoccerNetPoint& a, const SoccerNetPoint& b) {
        return a.side == 1 && b.side == 1 && by(a.pos.y - b.pos.y, a.pos.z > b.pos.z);
    });
    sort([&](const SoccerNetPoint& a, const SoccerNetPoint& b) {
        return a.side == 2 && b.side == 2 && by(a.pos.x - b.pos.x, a.pos.z > b.pos.z);
    });
    for (int k = 3; k < 5; ++k) {
        sort([&](const SoccerNetPoint& a, const SoccerNetPoint& b) {
            return a.side == k && b.side == k && by(a.pos.y - b.pos.y, a.pos.x > b.pos.x);
        });
    }
}

// the links along each side's grid, and how loose each point is. decomp2: futsal_net_init
static void link_net(SoccerNet& net) {
    std::vector<SoccerNetPoint>& points = net.points;
    const int count = static_cast<int>(points.size());
    int rows[5] = {}, cols[5] = {};
    for (int k = 1; k < 5; ++k) {
        for (int i = 0; i < count; ++i) {
            if (points[i].side != k) {
                continue;
            }
            cols[k]++;
            const bool last = i + 1 == count || points[i + 1].side != k ||
                              (k != 2 && std::fabs(points[i].pos.y - points[i + 1].pos.y) > 0.0001f) ||
                              (k == 2 && std::fabs(points[i].pos.x - points[i + 1].pos.x) > 0.0001f);
            rows[k] += last ? 1 : 0;
        }
        cols[k] = rows[k] > 0 ? cols[k] / rows[k] : 0;
    }
    rows[2]++;
    rows[3]++;
    rows[4]++;
    cols[3]++;
    cols[4]++;
    Vec3 most = {-10000, -10000, -10000}, least = {10000, 10000, 10000};
    for (const SoccerNetPoint& point : points) {
        if (point.side != 0) {
            most = {std::max(most.x, point.pos.x), std::max(most.y, point.pos.y), std::max(most.z, point.pos.z)};
            least = {std::min(least.x, point.pos.x), std::min(least.y, point.pos.y), std::min(least.z, point.pos.z)};
        }
    }
    net.max_x = most.x;
    net.max_z = most.z;
    net.min_z = least.z;
    for (int k = 1; k < 5; ++k) {
        if (rows[k] < 2 || cols[k] < 2) {
            continue;
        }
        const float across = 1.0f / static_cast<float>(cols[k] - 1), up = 1.0f / static_cast<float>(rows[k] - 1);
        Vec3 start = least, col = {0, 0, 0}, row = {0, 0, 0};
        if (k == 1) {
            start.x = most.x;
            row.y = (most.y - least.y) * up;
            col.z = (most.z - least.z) * across;
        } else if (k == 2) {
            start.y = most.y;
            row.x = (most.x - least.x) * up;
            col.z = (most.z - least.z) * across;
        } else {
            start.z = k == 3 ? most.z : least.z;
            row.y = (most.y - least.y) * up;
            col.x = (most.x - least.x) * across;
        }
        for (int i = 0; i < rows[k]; ++i) {
            for (int j = 0; j < cols[k]; ++j) {
                if (j == cols[k] - 1 && i == rows[k] - 1) {
                    continue;
                }
                const Vec3 at = start + col * static_cast<float>(j) + row * static_cast<float>(i);
                int corner = -1, next = -1, above = -1;
                for (int n = 0; n < count; ++n) {
                    if (points[n].side == 0) {
                        continue;
                    }
                    corner = squared(at, points[n].pos) < 0.0001f ? n : corner;
                    next = squared(at + col, points[n].pos) < 0.0001f ? n : next;
                    above = squared(at + row, points[n].pos) < 0.0001f ? n : above;
                }
                if (corner >= 0 && next >= 0) {
                    net.links.push_back({corner, next, 0});
                }
                if (corner >= 0 && above >= 0) {
                    net.links.push_back({corner, above, 0});
                }
            }
        }
    }
    for (SoccerNetLink& link : net.links) {
        link.len = std::sqrt(squared(points[link.a].pos, points[link.b].pos));
    }
    // from now on `side` is the edges a point is on
    for (SoccerNetPoint& point : points) {
        if (point.side == 0) {
            continue;
        }
        point.side = (std::fabs(point.pos.x - most.x) < 0.0001f ? 1 : 0) |
                     (std::fabs(point.pos.y - most.y) < 0.0001f ? 2 : 0) |
                     (std::fabs(point.pos.z - most.z) < 0.0001f ? 4 : 0) |
                     (std::fabs(point.pos.z - least.z) < 0.0001f ? 8 : 0);
        point.weight = point.fixed ? 0.0f : -1.0f;
    }
    // 0 for a fixed point, then 2, 8, 32 ... by the links away from one
    for (bool again = true; again;) {
        again = false;
        for (const SoccerNetLink& link : net.links) {
            SoccerNetPoint& a = points[link.a];
            SoccerNetPoint& b = points[link.b];
            if (a.side == 0 || b.side == 0) {
                continue;
            }
            if (a.weight >= 0 && b.weight < 0) {
                const float weight = a.weight < tiny ? -2.0f : 4 * -a.weight;
                if (a.weight > -1 - tiny || weight > b.weight) {
                    b.weight = weight;
                }
            } else if (b.weight >= 0 && a.weight < 0) {
                const float weight = b.weight < tiny ? -2.0f : 4 * -b.weight;
                if (b.weight > -1 - tiny || weight > a.weight) {
                    a.weight = weight;
                }
            }
        }
        for (const SoccerNetLink& link : net.links) {
            SoccerNetPoint& a = points[link.a];
            SoccerNetPoint& b = points[link.b];
            if (a.weight < -1 - tiny) {
                a.weight = -a.weight;
                again = true;
            } else if (b.weight < -1 - tiny) {
                b.weight = -b.weight;
                again = true;
            }
        }
    }
}

void load_soccer_net(SoccerNet& net, const Disc& disc, Renderer& renderer) {
    if (net.loaded) {
        return;
    }
    net.loaded = true;
    std::vector<std::uint8_t> gma, tpl;
    ModelSet set;
    std::string error;
    if (!disc_read(disc, "init/m_fut2.gma", gma, error) || !disc_read(disc, "init/m_fut2.tpl", tpl, error) ||
        !load_gma(gma, tpl, set, error, 2) || set.models.size() <= net_model) {
        SDL_Log("soccer net: %s", error.c_str());
        return;
    }
    // a point for each place the model has vertices. decomp2: futsal_net_init
    Model model = set.models[net_model];
    std::vector<int> point_of(model.vertices.size());
    for (std::size_t v = 0; v < model.vertices.size(); ++v) {
        const Vec3 pos = model.vertices[v].position;
        std::size_t j = 0;
        while (j < net.points.size() && squared(net.points[j].pos, pos) >= 0.00001f) {
            ++j;
        }
        point_of[v] = static_cast<int>(j);
        if (j < net.points.size()) {
            continue;
        }
        SoccerNetPoint point;
        point.fixed = pos.x < 16.0f || pos.x > 17.1f ||
                      (pos.x > 16.95f && pos.y > 1.5f &&
                       (std::fabs(pos.z) > 1.95f || std::fabs(pos.z - 0.84f) < 0.1f || std::fabs(0.84f + pos.z) < 0.1f)) ||
                      (pos.x > 16.95f && pos.y < 0.1f) || (std::fabs(pos.z) > 1.95f && pos.y < 0.1f);
        point.pos = point.prev = point.model = pos;
        point.vel = {0, 0, 0};
        point.side = pos.x > 16.95f ? 1 : pos.y > 1.5f ? 2 : pos.z > 0 ? 3 : 4;
        net.points.push_back(point);
    }
    // the sorts move points: each vertex follows its own
    for (std::size_t j = 0; j < net.points.size(); ++j) {
        net.points[j].rest = {static_cast<float>(j), 0, 0};
    }
    sort_points(net.points);
    std::vector<int> moved(net.points.size());
    for (std::size_t j = 0; j < net.points.size(); ++j) {
        moved[static_cast<std::size_t>(net.points[j].rest.x)] = static_cast<int>(j);
    }
    link_net(net);
    for (int i = 0; i < 1000; ++i) {
        run_net(net, false, {0, 0, 0});
    }
    for (SoccerNetPoint& point : net.points) {
        point.rest = point.pos;
    }
    if (net.points.size() > 255) {
        SDL_Log("soccer net: %zu points, more than a draw's bones", net.points.size());
        net.points.clear();
        return;
    }
    for (std::size_t v = 0; v < model.vertices.size(); ++v) {
        ModelVertex& vertex = model.vertices[v];
        vertex.bones[0] = static_cast<std::uint8_t>(moved[static_cast<std::size_t>(point_of[v])]);
        vertex.weights[0] = 1;
        vertex.weights[1] = vertex.weights[2] = vertex.weights[3] = 0;
    }
    model.bone_count = static_cast<int>(net.points.size());
    ModelSet one;
    one.textures = set.textures;
    one.models.push_back(std::move(model));
    net.model = renderer_upload_models(renderer, one);
}

void step_soccer_net(SoccerNet& net, const World& world, const SoccerPoses& poses) {
    const SoccerState& state = world.soccer.state;
    if (state.state != net.seen) {
        net.seen = state.state;
        if (state.state == SoccerStage::kickoff || state.state == SoccerStage::replay) {
            reset_net(net); // decomp2: futsal_kickoff_init, futsal_replay_init
        }
    }
    // decomp2: futsal_run_stage, futsal_net_main
    if (state.state != SoccerStage::game || state.goal_timer != 0) {
        run_net(net, true, poses.ball_pos);
    }
}

// decomp2: futsal_draw, the two goals' nets
void draw_soccer_net(const SoccerNet& net, Scene& scene) {
    if (net.model < 0 || net.points.empty()) {
        return;
    }
    const int first_bone = static_cast<int>(scene.bones.size());
    for (const SoccerNetPoint& point : net.points) {
        scene.bones.push_back(point.fixed ? identity() : translation(point.pos - point.model));
    }
    Mtx place = identity();
    add_model(scene, net.model, place, Sort::translucent).first_bone = first_bone;
    rotate_y(place, 0x8000);
    add_model(scene, net.model, place, Sort::translucent).first_bone = first_bone;
}
