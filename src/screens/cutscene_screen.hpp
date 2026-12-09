#pragma once
// What a Story scene puts over its picture: its fade objects, its lines of dialog, and the fades
// in and out round it. decomp2: scnplay_draw_obj SCNOBJ_FADE, dialog.c, story_cutscene.c
struct Canvas;
struct Cutscene;

void draw_cutscene_screen(Cutscene& cutscene, Canvas& canvas);
