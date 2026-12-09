#include "world/theatre.hpp"

#include "world/ending.hpp"
#include "world/staff_roll.hpp"
#include "world/step.hpp"

void watch_in_theatre(World& world, int item) {
    if (world.screen != Screen::menu || item < 0 || item >= theatre_items1) {
        return;
    }
    world.balls = {};
    world.run = {};
    world.run.course = item == theatre_ending_advanced ? Course::advanced
                       : item == theatre_ending_expert ? Course::expert
                                                       : Course::beginner;
    world.game = Game::one;
    world.screen = Screen::stage;
    if (item == theatre_staff_roll2) {
        world.theatre = 3;
        start_staff_roll2(world, Roll2Then::challenge);
        return;
    }
    if (item == theatre_staff_roll) {
        start_staff_roll(world);
        world.theatre = 2;
        return;
    }
    start_ending(world);
    world.theatre = 1;
    // nothing to put in the records after it
    for (Player& player : world.players) {
        player.record = record_unasked;
    }
}

bool leave_theatre(World& world) {
    if (world.theatre == 0) {
        return false;
    }
    go_to_menu(world); // which forgets the theatre
    return true;
}
