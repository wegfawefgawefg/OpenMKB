#pragma once
// THE PHYSICS EPOCH: WHICH SCOREBOARDS A RUN GOES ON.
//
// The online boards are kept by board and epoch, never by build: every run checked under the same epoch
// shares its board for good, whichever build played it. A build whose stage play changed (a new
// stage_hash, cmake/stage_hash.cmake) still ranks on the same boards; its runs wait on the service until
// its checker is installed, then count.
//
// Bump this ONLY when ranked play itself changes so much that old times and scores can't stand beside
// new ones (the ball's physics, collision, a stage's motion, how a time or score is counted). Bumping
// it opens new, empty boards for every board; the old ones stay on the service, no longer shown.
// A fix, a new feature, menus, sounds, drawing: never a bump.
//
// WHO DECIDES: the owner, and only the owner. Never bump it on your own judgement; ask, and say in
// docs/backlog.md (Scoreboards) when and why it went up.
//
// 1: the first boards (0.1.0, 2026-12-09) and every build since.
inline constexpr int physics_epoch = 1;
