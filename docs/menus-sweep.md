# Menus sweep (2026-12-17)

The rules: the main action first, then frequent things, then rare ones; leaving always last; related items together.
Game options is now **Rules** (the leader's rules and toys for what is being played), Options is **Settings** (your
own video, sound, controls). Each line: old order, new order, why.

## Pause menus

- Course: Continue, Retry, View stage, Exit game, Monkey, Party, Game options, Options -> Continue, Retry, View stage,
  (How to play), (Next stage / Vote to skip), (Watch), Monkey, Party, Rules, Settings, Exit game. Exit was in the
  middle; leaving goes last.
- Practice and Story: ..., How to play, Stage select, Exit game, Monkey, Party, Game options, Options -> ..., How to
  play, Monkey, Party, Rules, Settings, Stage select, Exit game. Stage select and Exit game are both ways out: last.
- Party game: Continue, How to play, Retry, Exit game, Watch, Monkey, Party, Game options, Options -> Continue, Retry, How
  to play, Watch, Monkey, Party, Rules, Settings, Exit game. Retry is the frequent one, second as in a course.
- From the menus: Continue, Monkey, Party, Game options, Options, Quit the game -> Continue, Monkey, Party, Rules,
  Settings, Quit the game. Renames only.

## Front menus

- First page small planks: Party, Monkey, Options, Invade, Stages, Theatre -> Party, Monkey, Stages, Invade,
  Theatre, Settings. Things to play first; Settings, the rare one, last.
- Title: Game Start, Options, Quit -> Game Start, Settings, Quit. Rename.
- Main game: game 1 Beginner, Advanced, Expert, Master; game 2 Story, Beginner, Advanced, Expert, Master -> the
  same, each game with a second row of its Extras under their courses (game 1: Beginner, Advanced, Expert Extra;
  game 2: Beginner, Advanced, Expert, Master Extra). A course isn't a mode: Extras are picked where courses are.
  Nothing locked, so all are there from the start (the originals offered an Extra only after its course).
- Mode page ("How to play it"): Original, Rush, Race, Practice, Beginner Extra -> title **Mode**; Original, Rush,
  Race, Practice. The Extra row is gone (now on Main game); picking an Extra comes here like any course.
- Extra badges: the mode page's trail showed the course's disc ("BE 10 STAGE") while the Extra had 3 floors ->
  game 1's Extras show their own BEGINNER EXTRA style plate (no count), game 2's the course disc with an Extra sign
  over its stage count. The description line gives the real count ("SMB1, Beginner Extra: 3 floors").
- Party games, Story's board, the party games' rules pages: order already right (Start first, then the rules).
  Descriptions reworded (below).

## Pages

- Settings: Video, Sound, Controls, Enhancements, Leaderboards -> Video, Sound, Controls, Enhancements.
  Leaderboards isn't a setting.
- Settings (settings2): Video, Sound, Controls, Enhancements -> Video, Camera, Sound, Controls, Views, Enhancements,
  Back. The camera rows and the split screens weren't video; the mouse's mode wasn't an enhancement.
- All stages: Game, the courses -> Game, the courses, Leaderboards. The boards sit with the best times.
- Party, online: Close/Leave the party, Hand the lead, Name, Players here, Who's here, Watch, Invasions, Bot
  invaders -> Who's here, Name, Players here, Watch, Invasions, Bot invaders, Hand the lead, Close/Leave the party.
  Leaving was first; now last.
- Party alone, Monkey, Rules, Video, Sound, Controls, Stick, Keys, Enhancements, Leaderboards, Theatre, Who's here,
  a member, Quit: order already right; unchanged.

## Words

- Mode descriptions: "Everyone to the goal, as the original" -> "Everyone reaches the goal, as in the original";
  "Best time, retry all you like" -> "Retry as often as you like; best time wins"; "One floor over and over" ->
  "Play one floor over and over". Rules' Mode row the same way, "the stage starts again" -> "the stage restarts".
- Party games: "Putt round" -> "Putt around"; "Fly, and land where the points are" -> "Fly, then land on the targets
  for points"; "Off to the start line" -> "Race around the track"; "the lowest ball first, the 9 wins the rack" ->
  "hit the lowest ball first; sinking the 9 wins"; "{accept} fires; shoot what flies" -> "{accept} to fire".
- Rules: "where nobody is" -> "fills the empty places / boats"; "Who is behind rolls" -> "Players behind roll"; "times
  round" -> "laps"; "level after them, extra innings" -> "a tie goes to extra innings"; "else {cancel}" ->
  "otherwise {cancel}"; "Changes come in next round" -> "Changes apply next round".
- "Story: ten worlds of ten stages" -> "10 worlds of 10 stages".

## Not changed

- `--page options` still opens Rules; `--page rules` is new.
- The World: Main game's items and the first page's order are World menu indexes, so the sim hash changes and the
  wire version is 99.
