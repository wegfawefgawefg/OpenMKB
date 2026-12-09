#include "screens/practice_menu.hpp"

#include "screens/ui.hpp"
#include "world/course.hpp"

#include <algorithm>

// seven rows (Expert, its Extra, Master) between the trail along the top and the description
static constexpr float cell_width = 46, cell_height = 36, grid_top = 138;

ItemPlace practice_place(int item) {
    return {320 + (static_cast<float>(item % 10) - 4.5f) * cell_width, grid_top + static_cast<float>(item / 10) * cell_height,
            cell_width / 2 - 2, cell_height / 2 - 2};
}

const char* practice_course_name(Course course) {
    switch (course) {
    case Course::beginner:
    case Course::beginner2:
        return "Beginner";
    case Course::advanced:
    case Course::advanced2:
        return "Advanced";
    case Course::expert:
    case Course::expert2:
        return "Expert";
    case Course::beginner_extra:
    case Course::beginner2_extra:
        return "Beginner Extra";
    case Course::advanced_extra:
    case Course::advanced2_extra:
        return "Advanced Extra";
    case Course::expert_extra:
    case Course::expert2_extra:
        return "Expert Extra";
    case Course::master:
    case Course::master2:
        return "Master";
    case Course::master2_extra:
        return "Master Extra";
    default:
        return "";
    }
}

std::string practice_words(const World& world, int item) {
    Course which = Course::none;
    int floor = 1;
    if (!practice_floor(world, static_cast<Course>(world.rush.picked_course), item, which, floor)) {
        return "";
    }
    return std::string(practice_course_name(which)) + " " + std::to_string(floor);
}

void draw_practice_item(Canvas& canvas, const ItemLook& item, const World& world, int index) {
    const Course picked_course = static_cast<Course>(world.rush.picked_course);
    Course which = Course::none;
    int floor = 1;
    if (!practice_floor(world, picked_course, index, which, floor)) {
        return;
    }
    const bool picked = world.menu.cursor == index;
    const bool master = which == Course::master || which == Course::master2 || which == Course::master2_extra;
    const bool extra = !master && which != picked_course;
    // the Extra's floors blue, the Master's red, as the original's buttons
    Colour colour = master  ? Colour{1, 0.6f, 0.45f, 1}
                    : extra ? Colour{0.6f, 0.9f, 1, 1}
                            : (picked ? ui_bright : ui_dull);
    if (picked) {
        colour = {std::min(1.0f, colour.r + 0.2f), std::min(1.0f, colour.g + 0.2f), std::min(1.0f, colour.b + 0.2f), 1};
    }
    colour.a = item.colour.a;
    const float width = cell_width - 6, height = cell_height - 6;
    draw_wood(canvas, item.x - width / 2, item.y - height / 2, width, height, item.colour.a);
    if (picked) {
        draw_fill(canvas, item.x - width / 2 + 4, item.y - height / 2 + 4, width - 8, height - 8,
                  rgb(255, 230, 90, 0.25f * item.colour.a));
    }
    draw_words(canvas, std::to_string(floor), item.x, item.y - 1, Align::centre, colour, picked ? 0.9f : 0.75f);
}
