# The stage-play sources: what a ranked run's replay goes through, from its RunStart to its end. Their
# stage_hash (cmake/stage_hash.cmake) is what a replay and the scoreboards go by, so it must change when
# stage play changes and only then.
#
# In: everything in src/math, src/disc, src/stage and src/world (the ball, collision, the stage and its
# motion and things, goals and falls, courses, Rush, Practice, invaders, the run's commands, the five
# ranked party games: Target, Golf, Bowling, Race, Fight), except the files below. A new file there is in
# until it is listed here.
#
# Out, each because a run never reaches it before it is over (watch_run ends a run as the stage leaves
# play: to the menus, a scene, the ending, the staff roll or name entry), or because what it does is
# never read by stage play:
#   - the menus, the options, the theatre, Story's saves and scenes, play points (game 2's, only shown),
#     the party games' prize-giving, game 1's ending, both staff rolls, both name entries;
#   - the party games that have no boards: Billiards, Dogfight, Soccer, Boat, Shot, Baseball, Tennis;
#   - src/formats (models, textures, motions: drawn, never stepped) and the disc data only those use;
#   - replay_old.cpp: which old builds share this stage play, which names this stage hash itself.
# Inside an included file, text between `// stage-hash: off` and `// stage-hash: on` is left out too
# (world.hpp's menu pages and World's fields for the things above): a run is built from its RunStart,
# never from a World's bytes, so World's layout counts only where stage play reads it.
#
# Their `*_is_sound` checks (party.cpp's world_is_sound calls them as a run starts) are left out with
# them: they only judge rules a run can't set.
set(openmkb_not_stage_play
    src/stage/ballpark_stage.cpp src/stage/ballpark_stage.hpp
    src/stage/bat_swing.cpp src/stage/bat_swing.hpp
    src/stage/ending_data.cpp src/stage/ending_data.hpp
    src/stage/scene_file.cpp src/stage/scene_file.hpp
    src/stage/shot_data.cpp src/stage/shot_data.hpp
    src/stage/soccer_data.cpp src/stage/soccer_data.hpp
    src/stage/tennis_walk.cpp src/stage/tennis_walk.hpp
    src/world/commend.cpp src/world/commend.hpp
    src/world/commend_games.cpp src/world/commend_games.hpp
    src/world/menu.cpp
    src/world/options.cpp src/world/options.hpp
    src/world/play_points.cpp src/world/play_points.hpp
    src/world/replay_old.cpp
    src/world/story_seed.cpp src/world/story_seed.hpp
    src/world/theatre.cpp src/world/theatre.hpp)
# whole families: the ending, staff rolls, name entries and the party games with no boards
set(openmkb_not_stage_play_globs
    src/world/ending*.?pp src/world/staff_roll*.?pp src/world/name_entry*.?pp
    src/world/billiards*.?pp src/world/dogfight*.?pp src/world/soccer*.?pp src/world/boat*.?pp
    src/world/shot*.?pp src/world/baseball*.?pp src/world/tennis*.?pp)

# root: the repository; out: the stage-play files, absolute, sorted
function(openmkb_stage_files root out)
    file(GLOB found RELATIVE "${root}"
        "${root}/src/math/*.?pp" "${root}/src/disc/*.?pp" "${root}/src/stage/*.?pp" "${root}/src/world/*.?pp")
    set(skip ${openmkb_not_stage_play})
    foreach(pattern IN LISTS openmkb_not_stage_play_globs)
        file(GLOB matched RELATIVE "${root}" "${root}/${pattern}")
        list(APPEND skip ${matched})
    endforeach()
    set(files "")
    foreach(file IN LISTS found)
        if(NOT file IN_LIST skip)
            list(APPEND files "${root}/${file}")
        endif()
    endforeach()
    list(SORT files)
    set(${out} ${files} PARENT_SCOPE)
endfunction()
