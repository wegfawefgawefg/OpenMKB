// The score card. decomp: mini_bowling.c
#include "world/bowling.hpp"

#include <algorithm>
#include <bit>

// decomp: bowlPatternsB
const BowlingPattern patterns[bowling_patterns] = {
    {0x3FF, "Standard"},    {0x134, "Bucket"},         {0x042, "Baby split"},
    {0x082, "One in the dark"}, {0x300, "Fit split"},  {0x20B, "Wash out"},
    {0x244, "Christmas tree"},  {0x210, "Dime store"}, {0x148, "Little three"},
    {0x248, "Big three"},
};

struct Split {
    std::uint16_t pins;
    const char* name;
};

static constexpr Split splits[] = {
    {0, ""}, // none
    {0, "split"},
    {0x006, "split \"making it fit\""},
    {0x018, "split \"making it fit\""},
    {0x030, "split \"making it fit\""},
    {0x0C0, "split \"making it fit\""},
    {0x180, "split \"making it fit\""},
    {0x300, "split \"making it fit\""},
    {0x028, "split \"rail road\""},
    {0x140, "split \"rail road\""},
    {0x280, "split \"cincinnati\""},
    {0x240, "split \"snake eye\""},
    {0x042, "\"baby split\""},
    {0x204, "\"baby split\""},
    {0x102, "\"baby split\""},
    {0x084, "\"baby split\""},
    {0x082, "split \"one in the dark\""},
    {0x104, "split \"one in the dark\""},
    {0x210, "split \"dime store\""},
    {0x060, "split \"6-7\""},
    {0x242, "split \"christmas tree\""},
    {0x244, "split \"christmas tree\""},
    {0x248, "split \"big three\""},
    {0x250, "split \"lily\""},
    {0x260, "split \"big three\""},
    {0x268, "split \"big four\""},
    {0x348, "split \"4-7-9-10\""},
    {0x2E8, "split \"big five\""},
    {0x368, "split \"big five\""},
};

const char* split_name(int split) {
    return split >= 0 && split < static_cast<int>(std::size(splits)) ? splits[split].name : "";
}

// decomp: bowl_name_split
static int find_split(unsigned standing) {
    static constexpr std::uint16_t not_splits[] = {
        0x00A, 0x012, 0x014, 0x024, 0x048, 0x088, 0x090, 0x110, 0x120, 0x220, 0x01A,
        0x04A, 0x08A, 0x092, 0x112, 0x034, 0x094, 0x114, 0x124, 0x224, 0x0C8, 0x190,
        0x320, 0x05A, 0x09A, 0x11A, 0x0CA, 0x192, 0x0B4, 0x134, 0x234, 0x194, 0x324,
        0x0DA, 0x15A, 0x19A, 0x1B4, 0x2B4, 0x334, 0x1DA, 0x3B4};
    if (std::popcount(standing) < 2 || (standing & 1)) {
        return 0;
    }
    if (std::find(std::begin(not_splits), std::end(not_splits), standing) != std::end(not_splits)) {
        return 0;
    }
    for (int i = 2; i < static_cast<int>(std::size(splits)); ++i) {
        if (splits[i].pins == standing) {
            return i;
        }
    }
    return 1;
}

void clear_card(ScoreCard& card) {
    card = {};
    card.frame_scores.fill(-1);
    card.frame = 1;
    card.ball = 1;
    card.balls_left = 11;
}

static void add_up(ScoreCard& card);

void catch_up_card(ScoreCard& card, int frame, bool strike) {
    if (card.frame >= frame) {
        return;
    }
    for (int i = std::max(card.frame - 1, 0); i < frame - 1 && i < (strike ? strike_frames : bowling_frames); ++i) {
        if (strike) {
            card.kinds[static_cast<std::size_t>(i)] = RollKind::zero;
            card.pins[static_cast<std::size_t>(i)] = 0;
            continue;
        }
        card.kinds[static_cast<std::size_t>(i * 2)] = RollKind::zero;
        card.kinds[static_cast<std::size_t>(i * 2 + 1)] = RollKind::miss;
        card.pins[static_cast<std::size_t>(i * 2)] = card.pins[static_cast<std::size_t>(i * 2 + 1)] = 0;
    }
    card.frame = static_cast<std::uint8_t>(frame);
    card.ball = 1;
    if (!strike) {
        add_up(card);
    }
}

void drop_frame_rolls(ScoreCard& card, bool strike) {
    if (card.frame < 1 || card.frame > (strike ? strike_frames : bowling_frames)) {
        return;
    }
    for (int i = (card.frame - 1) * (strike ? 1 : 2); i < bowling_rolls; ++i) {
        card.kinds[static_cast<std::size_t>(i)] = RollKind::none;
        card.pins[static_cast<std::size_t>(i)] = 0;
    }
    card.ball = 1;
    card.split = 0;
    if (!strike) {
        add_up(card);
    }
}

int card_frames(const Bowling& bowling) {
    return bowling.strike ? strike_frames : bowling_frames;
}

int last_roll(const Bowling& bowling, const ScoreCard& card) {
    return bowling.strike ? std::clamp(card.frame - 1, 0, strike_frames - 1) : roll_index(card);
}

// decomp2: bowl_score_strike. The run of strikes goes on to the twentieth, PERFECT
void score_strike(ScoreCard& card, unsigned standing) {
    const auto at = static_cast<std::size_t>(std::clamp(card.frame - 1, 0, strike_frames - 1));
    const int down = 10 - std::popcount(standing);
    card.pins[at] = static_cast<std::int8_t>(std::clamp(down, 0, 10));
    card.kinds[at] = down >= 10 ? RollKind::strike : down > 0 ? RollKind::pins : RollKind::zero;
    card.split = 0;
    card.strikes = down >= 10 ? static_cast<std::uint8_t>(std::min(card.strikes + 1, strike_frames)) : 0;
    int total = 0;
    for (int i = 0; i < strike_frames; ++i) {
        total += card.pins[static_cast<std::size_t>(i)];
    }
    card.total = static_cast<std::int16_t>(total);
}

// decomp2: bowl_strike_end
void next_strike_frame(ScoreCard& card) {
    card.ball = 1;
    card.frame = static_cast<std::uint8_t>(std::min(card.frame + 1, strike_frames + 1));
}

int roll_index(const ScoreCard& card) {
    return std::clamp((card.frame - 1) * 2 + card.ball - 1, 0, bowling_rolls - 1);
}

// decomp: bowl_score_roll
void score_roll(ScoreCard& card, unsigned standing) {
    const auto at = static_cast<std::size_t>(roll_index(card));
    const bool tenth = card.frame == bowling_frames;
    // on a full rack, or on what the roll before left
    const RollKind before = card.ball == 1 ? RollKind::none : card.kinds[at - 1];
    const bool fresh = card.ball == 1 ||
                       (tenth && (before == RollKind::strike || before == RollKind::spare));
    const int left = std::popcount(standing);
    const int down = 10 - left - (fresh ? 0 : card.pins[at - 1]);
    // the tenth frame's third ball after a strike and then some: what the second left
    card.pins[at] = static_cast<std::int8_t>(std::clamp(down, 0, 10));
    card.split = 0;

    RollKind kind = RollKind::pins;
    if (left == 0) {
        kind = fresh ? RollKind::strike : RollKind::spare;
    } else if (down <= 0) {
        kind = fresh ? RollKind::zero : RollKind::miss;
    } else if (fresh && card.ball < 3) {
        card.split = static_cast<std::uint8_t>(find_split(standing));
        kind = card.split ? RollKind::split : RollKind::pins;
    }
    card.kinds[at] = kind;
    card.strikes =
        kind == RollKind::strike ? static_cast<std::uint8_t>(std::min(card.strikes + 1, 12)) : 0;
}

// decomp: bowl_score_next_frame, bowl_add_up_total
static void add_up(ScoreCard& card) {
    int so_far = 0;
    int total = 0;
    bool known = true;
    for (int frame = 0; frame < bowling_frames; ++frame) {
        const auto at = static_cast<std::size_t>(frame * 2);
        const bool tenth = frame == bowling_frames - 1;
        const bool strike = card.kinds[at] == RollKind::strike;
        const bool spare = card.kinds[at + 1] == RollKind::spare;
        // the rolls that count for it: its own, and the next ones after a strike or spare
        const bool extra = strike || spare || (tenth && card.kinds[at + 1] == RollKind::strike);
        const int wanted = extra ? 3 : 2;
        int found = 0;
        int score = 0;
        for (std::size_t i = at; i < bowling_rolls && found < wanted; ++i) {
            if (card.kinds[i] != RollKind::none) {
                score += card.pins[i];
                found += 1;
            }
        }
        total += score;
        so_far += score;
        known = known && found == wanted;
        card.frame_scores[static_cast<std::size_t>(frame)] =
            static_cast<std::int16_t>(known ? so_far : -1);
    }
    card.total = static_cast<std::int16_t>(total);
}

// decomp: bowl_roll_end
bool next_roll(ScoreCard& card) {
    const RollKind kind = card.kinds[static_cast<std::size_t>(roll_index(card))];
    add_up(card);
    bool over = card.ball >= 2 || kind == RollKind::strike;
    if (card.frame >= bowling_frames) {
        const bool earned = kind == RollKind::strike || kind == RollKind::spare ||
                            card.kinds[18] == RollKind::strike;
        over = card.ball >= 3 || (card.ball == 2 && !earned);
    }
    if (over) {
        card.ball = 1;
        card.frame = static_cast<std::uint8_t>(std::min(card.frame + 1, bowling_frames + 1));
    } else {
        card.ball += 1;
    }
    return over;
}

static bool card_is_sound(const ScoreCard& card, int frames) {
    bool sound = card.frame <= frames + 1 && card.ball >= 1 && card.ball <= 3 &&
                 (card.ball < 3 || card.frame == bowling_frames) && card.strikes <= (frames > bowling_frames ? frames : 12) &&
                 card.split < std::size(splits) && card.pattern < bowling_patterns &&
                 card.balls_left <= 11;
    for (const RollKind kind : card.kinds) {
        sound = sound && kind <= RollKind::miss;
    }
    for (const std::int8_t pins : card.pins) {
        sound = sound && pins >= 0 && pins <= 10;
    }
    for (const std::int16_t score : card.frame_scores) {
        sound = sound && score >= -1 && score <= 300;
    }
    return sound && card.total >= 0 && card.total <= 330;
}

bool bowling_is_sound(const Bowling& bowling) {
    bool sound = bowling.phase <= BowlingPhase::results && bowling.turns <= 1 &&
                 bowling.challenge <= 1 && bowling.special <= 3 && bowling.nine <= 1 && bowling.strike <= 1 && bowling.steps >= 0 && bowling.steps < 1 << 30;
    for (const Bowler& bowler : bowling.bowlers) {
        sound = sound && bowler.state <= BowlerState::result && bowler.machine >= 0 &&
                bowler.machine <= 12000 && bowler.lane_kind <= 14 && bowler.timer >= -1000000 && bowler.timer <= 1000000 &&
                bowler.view <= BowlView::ride && (!bowler.in || card_is_sound(bowler.card, card_frames(bowling)));
    }
    return sound;
}
