// Monkey Soccer's people: who is on which team, each person's pad and the man he runs, and the
// switch to the man nearest the ball. The original has one pad and one cursor a team; here each
// person on a team has his own, the team's first person's pad is the team's, and two people never
// hold one man. decomp2: mini_futsal.c (futsal_read_pad, change_tactics, futsal_pick_cursors)
#include "math/trig.hpp"
#include "world/soccer.hpp"
#include "world/soccer_play.hpp"
#include "world/world.hpp"

SoccerPad& pad_of(Soccer& soccer, const SoccerMan& man) {
    if (man.person >= 0 && man.person < max_players) {
        return soccer.person_pads[man.person];
    }
    return soccer.pads[man.team % 2];
}

const SoccerPad& pad_of(const Soccer& soccer, const SoccerMan& man) {
    if (man.person >= 0 && man.person < max_players) {
        return soccer.person_pads[man.person];
    }
    return soccer.pads[man.team % 2];
}

// the first person on a team, -1 none
static int first_person(const Soccer& soccer, int team) {
    for (int p = 0; p < max_players; ++p) {
        if (soccer.man_of[p] >= 0 && soccer.team_of[p] == team) {
            return p;
        }
    }
    return -1;
}

// a person takes a man nobody else holds
static void take_man(Soccer& soccer, int person, int man) {
    const int old = soccer.man_of[person];
    if (old == man || soccer.men[man].person >= 0) {
        return;
    }
    if (old >= 0) {
        soccer.men[old].person = -1;
    }
    soccer.men[man].person = static_cast<std::int8_t>(person);
    soccer.man_of[person] = static_cast<std::int8_t>(man);
    const int team = soccer.men[man].team;
    if (first_person(soccer, team) == person) {
        soccer.state.cursor[team] = static_cast<std::int8_t>(man);
    }
}

// who is on which team (in turn by number, or all against the computer; four a side at most), and
// each takes the first free outfield man of his team, the team's cursor first
void hand_out_men(World& world) {
    Soccer& soccer = world.soccer;
    std::array<int, 2> count = {0, 0};
    int next = 0;
    for (SoccerMan& man : soccer.men) {
        man.person = -1;
    }
    for (int p = 0; p < max_players; ++p) {
        soccer.man_of[p] = -1;
        if (!plays(world.players[p])) {
            continue;
        }
        int team = world.soccer_rules.teams || world.soccer.state.mode == 1 ? 0 : next; // the tournament: all on one
        if (count[team] >= soccer_people_a_side) {
            team = 1 - team;
        }
        if (count[team] >= soccer_people_a_side) {
            continue;
        }
        soccer.team_of[p] = static_cast<std::uint8_t>(team);
        count[team] += 1;
        next = 1 - next;
    }
    // the computer's men are drawn in the slots nobody is in, wearing their team's colour
    for (int p = 0; p < max_players; ++p) {
        if (!world.players[p].here) {
            world.players[p].ball_colour = static_cast<std::uint8_t>(p % 2);
            world.players[p].monkey = static_cast<std::uint8_t>(p % 4);
        }
    }
    for (int team = 0; team < 2; ++team) {
        soccer.match.com[team] = count[team] == 0;
        int cursor = soccer.state.cursor[team];
        if (cursor / soccer_side != team || cursor % soccer_side == soccer_keeper) {
            cursor = team * soccer_side;
        }
        for (int p = 0; p < max_players; ++p) {
            if (!plays(world.players[p]) || soccer.team_of[p] != team || soccer.man_of[p] >= 0) {
                continue;
            }
            int man = cursor;
            for (int i = 0; soccer.men[man].person >= 0 && i < soccer_side; ++i) {
                man = team * soccer_side + i;
            }
            if (soccer.men[man].person < 0 && man % soccer_side != soccer_keeper) {
                soccer.men[man].person = static_cast<std::int8_t>(p);
                soccer.man_of[p] = static_cast<std::int8_t>(man);
            }
        }
        const int first = first_person(soccer, team);
        if (first >= 0) {
            soccer.state.cursor[team] = soccer.man_of[first];
        }
    }
}

// a person's pad as the original reads a controller: GameCube bits, the stick on the pitch (the
// d-pad when it is near the middle), A and B for one frame. decomp2: futsal_read_pad
static void read_pad(SoccerPad& pad, const PadInput& input) {
    const std::uint16_t old = pad.held;
    std::uint16_t held = 0;
    const std::pair<std::uint16_t, std::uint16_t> map[] = {
        {button_a, soccer_pad_a},       {button_b, soccer_pad_b},         {button_x, soccer_pad_x},
        {button_y, soccer_pad_y},       {button_z, soccer_pad_z},         {button_l, soccer_pad_l},
        {button_r, soccer_pad_r},       {button_start, soccer_pad_start}, {button_up, soccer_pad_up},
        {button_down, soccer_pad_down}, {button_left, soccer_pad_left},   {button_right, soccer_pad_right},
    };
    for (const auto& [ours, theirs] : map) {
        if (input.held & ours) {
            held |= theirs;
        }
    }
    pad.held = held;
    pad.pressed = static_cast<std::uint16_t>(held & ~old);
    pad.stick = {0.016666668f * input.stick_x, 0, 0.016666668f * -static_cast<float>(input.stick_y)};
    const float x = pad.stick.x < 0 ? -pad.stick.x : pad.stick.x;
    const float z = pad.stick.z < 0 ? -pad.stick.z : pad.stick.z;
    pad.tilt = x > z ? x : z;
    if (pad.tilt < 0.13333334f) {
        pad.neutral = 1;
        if (held & soccer_pad_left) {
            pad.stick.x = -1;
            pad.neutral = 0;
        }
        if (held & soccer_pad_right) {
            pad.stick.x = 1;
            pad.neutral = 0;
        }
        if (held & soccer_pad_up) {
            pad.stick.z = -1;
            pad.neutral = 0;
        }
        if (held & soccer_pad_down) {
            pad.stick.z = 1;
            pad.neutral = 0;
        }
        if (pad.neutral) {
            pad.tilt = 0;
            pad.stick.x = pad.stick.z = 0;
        } else {
            normalize(pad.stick);
            pad.tilt = 1;
        }
    } else {
        normalize(pad.stick);
        pad.neutral = 0;
    }
}

static void count_down(SoccerPad& pad) {
    if (pad.timer_a > 0) {
        pad.timer_a -= 1;
    }
    if (pad.timer_b > 0) {
        pad.timer_b -= 1;
    }
    if (pad.pressed & soccer_pad_a) {
        pad.timer_a = 1;
    }
    if (pad.pressed & soccer_pad_b) {
        pad.timer_b = 1;
    }
}

// every person's pad, and each team's: its first person's, or the computer's
// decomp2: read_pads, futsal_read_pad
void read_pads(World& world) {
    Soccer& soccer = world.soccer;
    for (int p = 0; p < max_players; ++p) {
        SoccerPad& pad = soccer.person_pads[p];
        if (soccer.man_of[p] < 0) {
            pad = {};
            continue;
        }
        read_pad(pad, world.players[p].input);
        count_down(pad);
    }
    for (int team = 0; team < 2; ++team) {
        SoccerPad& pad = soccer.pads[team];
        const int first = first_person(soccer, team);
        if (first < 0) {
            cpu_pad(world, pad, team);
            count_down(pad);
            continue;
        }
        pad = soccer.person_pads[first];
        pad.timer_a = pad.timer_b = 0; // the presses count on the person's own pad
    }
}

// L and R change a team's tactics: anyone on it. decomp2: change_tactics
void change_tactics(Soccer& soccer) {
    for (int team = 0; team < 2; ++team) {
        std::uint16_t pressed = soccer.pads[team].pressed;
        for (int p = 0; p < max_players; ++p) {
            if (soccer.man_of[p] >= 0 && soccer.team_of[p] == team) {
                pressed |= soccer.person_pads[p].pressed;
            }
        }
        if ((pressed & soccer_pad_l) && soccer.match.tactics[team] > 0) {
            soccer.match.tactics[team] -= 1;
        }
        if ((pressed & soccer_pad_r) && soccer.match.tactics[team] < 2) {
            soccer.match.tactics[team] += 1;
        }
    }
}

// against a dribbler: the stick picks which of the four to go for (the one pointed at that is
// nearest the ball). decomp2: futsal_pick_cursors (its first half)
static int point_at_man(const Soccer& soccer, const SoccerPad& pad, int old, int person) {
    const SoccerState& state = soccer.state;
    const int team = 1 - state.attack;
    const SoccerMan& other = soccer.men[state.attack * soccer_side];
    const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
    int best = old;
    int best_time = 600;
    for (int i = 0; i < 4; ++i) {
        const SoccerMan& man = soccer.men[team * soccer_side + i];
        if (man.person >= 0 && man.person != person) {
            continue;
        }
        const int time = state.dribble ? man.meet_time : man.ball_time;
        const Vec3 vel = state.dribble ? man.meet_vel : man.ball_vel;
        if (best_time <= time) {
            continue;
        }
        Vec3 dir = ball - man.pos;
        normalize(dir);
        bool pointed = dot(pad.stick, dir) > 0.70710677f;
        if (!pointed) {
            dir = other.pos - man.pos;
            normalize(dir);
            pointed = dot(pad.stick, dir) > 0.70710677f;
        }
        if (!pointed) {
            dir = vel;
            normalize(dir);
            pointed = dot(pad.stick, dir) > 0.70710677f;
        }
        if (pointed) {
            best_time = time;
            best = man.index;
        }
    }
    return best;
}

// whose ball it is, and which man each pad runs. decomp2: futsal_pick_cursors
void pick_cursors(World& world) {
    Soccer& soccer = world.soccer;
    SoccerState& state = soccer.state;
    const SoccerMan& holder = soccer.men[state.ball_player];
    if (state.field == SoccerField::dribble && soccer.men[state.cursor[1 - holder.team]].meet_time > 40) {
        if (pad_of(soccer, holder).tilt <= tiny) {
            state.field = SoccerField::loose;
            state.dribble = 0;
        }
        const int team = 1 - state.attack;
        if (soccer.match.com[team]) {
            const SoccerPad& pad = soccer.pads[team];
            if (pad.tilt > tiny) {
                state.cursor[team] = static_cast<std::int8_t>(point_at_man(soccer, pad, state.cursor[team], -1));
                state.chaser = state.cursor[team];
            }
        } else {
            for (int p = 0; p < max_players; ++p) {
                if (soccer.man_of[p] < 0 || soccer.team_of[p] != team || soccer.person_pads[p].tilt <= tiny) {
                    continue;
                }
                take_man(soccer, p, point_at_man(soccer, soccer.person_pads[p], soccer.man_of[p], p));
                if (first_person(soccer, team) == p) {
                    state.chaser = state.cursor[team];
                }
            }
        }
    }
    if (state.field == SoccerField::passget && soccer.ball.cur > state.pass_frames + 4) {
        state.field = SoccerField::loose;
    }
    if (state.field == SoccerField::loose || state.field == SoccerField::passget) {
        // each team's man first to the ball; a keeper only after his own kick
        std::array<int, 2> times = {601, 601};
        std::array<int, 2> who = {0, 5};
        for (int i = 0; i < soccer_men; ++i) {
            const SoccerMan& man = soccer.men[i];
            const int team = i / soccer_side;
            int time = man.ball_time;
            if (i % soccer_side == soccer_keeper) {
                time = soccer.ball.kicker != i ? 600 : man.ball_time + 30;
            }
            if (time < times[team]) {
                times[team] = time;
                who[team] = i;
            }
        }
        state.dribble = 0;
        for (int team = 0; team < 2; ++team) {
            if (soccer.match.com[team]) {
                const SoccerMan& cursor = soccer.men[state.cursor[team]];
                if (soccer.pads[team].tilt > tiny && cursor.ball_time > 40) {
                    state.cursor[team] = static_cast<std::int8_t>(who[team]);
                } else {
                    who[team] = state.cursor[team];
                }
                continue;
            }
            // a person whose man is far from the ball switches to the nearest, if nobody holds him
            for (int p = 0; p < max_players; ++p) {
                if (soccer.man_of[p] < 0 || soccer.team_of[p] != team) {
                    continue;
                }
                if (soccer.person_pads[p].tilt > tiny && soccer.men[soccer.man_of[p]].ball_time > 40) {
                    take_man(soccer, p, who[team]);
                }
            }
            if (soccer.men[who[team]].person < 0) {
                // nobody took him: the ball is the people's, the nearest of theirs
                int best = 601;
                for (int p = 0; p < max_players; ++p) {
                    const int m = soccer.man_of[p];
                    if (m >= 0 && soccer.team_of[p] == team && soccer.men[m].ball_time < best) {
                        best = soccer.men[m].ball_time;
                        who[team] = m;
                    }
                }
            }
        }
        const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
        int first = times[0] < times[1] ? 0 : 1;
        if (times[0] == times[1]) {
            const SoccerMan& a = soccer.men[who[0]];
            const SoccerMan& b = soccer.men[who[1]];
            first = sum_of_squares(a.pos.x - ball.x, a.pos.z - ball.z) < sum_of_squares(b.pos.x - ball.x, b.pos.z - ball.z)
                        ? 0
                        : 1;
        }
        state.ball_player = static_cast<std::int8_t>(who[first]);
        state.chaser = static_cast<std::int8_t>(who[1 - first]);
    }
    if (state.field == SoccerField::passget) {
        const int team = state.receiver / soccer_side;
        if (state.ball_player / soccer_side != team) {
            state.chaser = state.ball_player;
        }
        state.ball_player = state.receiver;
        // the receiver is run by the one who passed, or the team's first person
        if (soccer.match.com[team]) {
            state.cursor[team] = state.receiver;
        } else if (soccer.men[state.receiver].person < 0) {
            const int passer = soccer.men[state.passer].person;
            const int person = passer >= 0 && soccer.team_of[passer] == team ? passer : first_person(soccer, team);
            if (person >= 0) {
                take_man(soccer, person, state.receiver);
            }
        }
    }
    if (state.field != SoccerField::pass && state.field != SoccerField::shoot && state.field != SoccerField::passget) {
        const SoccerMan& man = soccer.men[state.ball_player];
        const Vec3 ball = soccer.ball.pos[soccer.ball.cur];
        const bool close = sum_of_squares(man.pos.x - ball.x, man.pos.z - ball.z) < 9.0f && man.ball_time < 60;
        state.field = close ? SoccerField::dribble : SoccerField::loose;
    }
}
