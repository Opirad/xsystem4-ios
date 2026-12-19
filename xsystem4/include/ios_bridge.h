/* Copyright (C) 2026 xsystem4 contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://gnu.org/licenses/>.
 */

#ifndef SYSTEM4_IOS_BRIDGE_H
#define SYSTEM4_IOS_BRIDGE_H

#include <stdbool.h>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_IPHONE

struct SDL_Window;

#ifdef __cplusplus
extern "C" {
#endif

void xsystem4_ios_attach_overlay(struct SDL_Window *window);
void xsystem4_ios_get_safe_area_insets(struct SDL_Window *window, int *top, int *left, int *bottom, int *right);
const char *xsystem4_ios_documents_dir(void);
void xsystem4_ios_screenshot_saved(const char *path);

bool xsystem4_ios_play_movie(const char *path, int volume);
void xsystem4_ios_stop_movie(void);
void xsystem4_ios_set_movie_volume(int volume);
bool xsystem4_ios_movie_is_playing(void);

int xsystem4_main(int argc, char *argv[]);

#ifdef __cplusplus
}
#endif

#endif /* defined(__APPLE__) && TARGET_OS_IPHONE */

#endif /* SYSTEM4_IOS_BRIDGE_H */
