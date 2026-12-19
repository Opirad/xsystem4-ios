/* Copyright (C) 2019 Nunuhara Cabbage <nunuhara@haniwa.technology>
 * Copyright (C) 2000- Fumihiko Murata <fmurata@p1.tcnet.ne.jp>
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

#include <SDL.h>
#include "input.h"
#include "gfx/gl.h"
#include <cglm/cglm.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

#include "system4.h"
#include "system4/cg.h"
#include "system4/file.h"
#include "system4/utfsjis.h"

#include "gfx/gfx.h"
#include "gfx/private.h"
#include "icon.h"
#include "xsystem4.h"

#ifdef __APPLE__
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
#define XSYS4_IOS 1
#include "ios_bridge.h"
#endif
#endif

struct sdl_private sdl;

static const GLchar glsl_preamble[] =
#ifdef USE_GLES
	"#version 300 es\n"
	"precision highp float;\n"
	"precision highp int;\n";
#else
	"#version 140\n";
#endif

/*
 * Transform from the window coordinate system -> clip-space.
 *
 * Window CS:  x= 0..w, y= 0..h (+y down)
 * clip-space: x=-1..1, y=-1..1 (+y up)
 *
 * +-                 -+
 * | 2/w   0    0   -1 |
 * |  0   -2/h  0    1 |
 * |  0    0    2   -1 |
 * |  0    0    0    1 |
 * +-                 -+
 */
static mat4 world_view_transform = MAT4(
	0, 0, 0, -1,
	0, 0, 0, -1,
	0, 0, 1, -1,
	0, 0, 0,  1);

static struct shader default_shader;

static GLuint main_surface_fb;
static GLint screen_fb = 0;
#ifdef XSYS4_IOS
static bool app_in_background = false;

static int ios_lifecycle_event_watch(void *userdata, SDL_Event *event)
{
	(void)userdata;
	if (event->type == SDL_APP_WILLENTERBACKGROUND) {
		app_in_background = true;
		glFinish();
	} else if (event->type == SDL_APP_DIDENTERFOREGROUND) {
		app_in_background = false;
	}
	return 0;
}
#endif
static struct texture main_surface;
static struct texture *view = &main_surface;
static GLint max_texture_size;
static SDL_Color clear_color = { 0, 0, 0, 255 };
static float frame_rate;
static bool wait_vsync = false;

static GLchar *read_shader_file(const char *path)
{
	GLchar *source = SDL_LoadFile(path, NULL);
#ifdef XSYS4_IOS
	if (!source) {
		char *base = SDL_GetBasePath();
		if (base) {
			char full_path[PATH_MAX];
			snprintf(full_path, PATH_MAX, "%s%s", base, path);
			SDL_free(base);
			source = SDL_LoadFile(full_path, NULL);
		}
	}
#endif
	if (!source) {
		char full_path[PATH_MAX];
		snprintf(full_path, PATH_MAX, XSYS4_DATA_DIR "/%s", path);
		source = SDL_LoadFile(full_path, NULL);
		if (!source)
			ERROR("Failed to load shader file %s", full_path, strerror(errno));
	}
	return source;
}

GLuint gfx_load_shader_file(const char *path, GLenum type, const char *defines)
{
	GLint shader_compiled;
	GLuint shader;
	const GLchar *source[3] = {
		glsl_preamble,
		defines ? defines : "",
		read_shader_file(path)
	};
	shader = glCreateShader(type);
	glShaderSource(shader, 3, source, NULL);
	glCompileShader(shader);
	glGetShaderiv(shader, GL_COMPILE_STATUS, &shader_compiled);
	if (!shader_compiled) {
		GLint len;
		glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
		char *infolog = xmalloc(len + 1);
		glGetShaderInfoLog(shader, len, NULL, infolog);
		ERROR("Failed to compile shader %s: %s", path, infolog);
	}
	SDL_free((char*)source[2]);
	return shader;
}

void gfx_load_shader(struct shader *dst, const char *vertex_shader_path, const char *fragment_shader_path)
{
	GLuint program = glCreateProgram();
	GLuint vertex_shader = gfx_load_shader_file(vertex_shader_path, GL_VERTEX_SHADER, NULL);
	GLuint fragment_shader = gfx_load_shader_file(fragment_shader_path, GL_FRAGMENT_SHADER, NULL);

	glAttachShader(program, vertex_shader);
	glAttachShader(program, fragment_shader);
	glBindAttribLocation(program, 0, "vertex_pos");
	glBindAttribLocation(program, 1, "vertex_uv");
	glLinkProgram(program);

	GLint link_success;
	glGetProgramiv(program, GL_LINK_STATUS, &link_success);
	if (!link_success)
		ERROR("Failed to link shader: %s, %s", vertex_shader_path, fragment_shader_path);

	dst->program = program;
	dst->world_transform = glGetUniformLocation(program, "world_transform");
	dst->view_transform = glGetUniformLocation(program, "view_transform");
	dst->texture = glGetUniformLocation(program, "tex");
	dst->vertex_pos = glGetAttribLocation(program, "vertex_pos");
	dst->vertex_uv = glGetAttribLocation(program, "vertex_uv");
	dst->prepare = NULL;
}

static int gl_initialize(void)
{
	gfx_load_shader(&default_shader, "shaders/render.v.glsl", "shaders/render.f.glsl");

	const struct gfx_vertex vertex_data[] = {
		//  x,   y,   z,   w,   u,   v
		{ 0.f, 0.f, 0.f, 1.f, 0.f, 0.f },
		{ 1.f, 0.f, 0.f, 1.f, 1.f, 0.f },
		{ 0.f, 1.f, 0.f, 1.f, 0.f, 1.f },
		{ 1.f, 1.f, 0.f, 1.f, 1.f, 1.f }
	};

	const GLuint rect_index_data[] = { 0, 1, 3, 2 };
	const GLuint line_index_data[] = { 0, 3 };

	glGenVertexArrays(1, &sdl.gl.vao);
	glBindVertexArray(sdl.gl.vao);

	glGenBuffers(1, &sdl.gl.vbo);
	glBindBuffer(GL_ARRAY_BUFFER, sdl.gl.vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertex_data), vertex_data, GL_STATIC_DRAW);
	glGenBuffers(1, &sdl.gl.quad_vbo);

	glGenBuffers(1, &sdl.gl.rect_ibo);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sdl.gl.rect_ibo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, 4 * sizeof(GLuint), rect_index_data, GL_STATIC_DRAW);

	glGenBuffers(1, &sdl.gl.line_ibo);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sdl.gl.line_ibo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, 2 * sizeof(GLuint), line_index_data, GL_STATIC_DRAW);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	glBindVertexArray(0);

	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_texture_size);

	return 0;
}

static void set_window_title(void)
{
	char title[1024] = { [1023] = 0 };
	char *game_name = sjis2utf(config.game_name, 0);
	snprintf(title, 1023, "%s - XSystem4", game_name);
	free(game_name);

	SDL_SetWindowTitle(sdl.window, title);
}

static bool gfx_initialized = false;

/*
 * Reduce window size if the display resolution is smaller than the game
 * resolution.
 */
static void init_window_size(void)
{
#if !defined(__ANDROID__) && !defined(XSYS4_IOS)
	int display_id = SDL_GetWindowDisplayIndex(sdl.window);
	if (display_id < 0)
		return;

	SDL_Rect bounds;
	if (SDL_GetDisplayUsableBounds(display_id, &bounds) < 0)
		return;

	int w, h;
	SDL_GetWindowSize(sdl.window, &w, &h);
	if (bounds.w > w && bounds.h > h)
		return;

	int border_top, border_bot;
	if (SDL_GetWindowBordersSize(sdl.window, &border_top, NULL, &border_bot, NULL) < 0)
		return;

	int scaled_h = bounds.h - (border_top + border_bot);
	int scaled_w = ((float)scaled_h / h) * w;
	int scaled_x = bounds.w / 2 - scaled_w / 2;

	SDL_SetWindowSize(sdl.window, scaled_w, scaled_h);
	SDL_SetWindowPosition(sdl.window, bounds.x + scaled_x, bounds.y + border_top);
#endif
}

int gfx_init(void)
{
	if (gfx_initialized)
		return true;

	uint32_t flags = SDL_INIT_VIDEO | SDL_INIT_AUDIO;
	if (config.joypad)
		flags |= SDL_INIT_GAMECONTROLLER;
	if (SDL_Init(flags) < 0)
		ERROR("SDL_Init failed: %s", SDL_GetError());

#ifdef USE_GLES
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif

	sdl.format = SDL_AllocFormat(SDL_PIXELFORMAT_RGBA32);
	Uint32 win_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
#ifdef XSYS4_IOS
	win_flags |= SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_FULLSCREEN;
#endif
	sdl.window =  SDL_CreateWindow("XSystem4",
				       SDL_WINDOWPOS_UNDEFINED,
				       SDL_WINDOWPOS_UNDEFINED,
				       config.view_width,
				       config.view_height,
				       win_flags);
	if (!sdl.window)
		ERROR("SDL_CreateWindow failed: %s", SDL_GetError());

	set_window_title();

	sdl.gl.context = SDL_GL_CreateContext(sdl.window);
	if (!sdl.gl.context)
		ERROR("SDL_GL_CreateContext failed: %s", SDL_GetError());
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &screen_fb);

#ifndef USE_GLES
	glewExperimental = GL_TRUE;
	GLenum err = glewInit();
	if (err != GLEW_OK && err != GLEW_ERROR_NO_GLX_DISPLAY)
		ERROR("glewInit failed");
#endif

	SDL_GL_SetSwapInterval(wait_vsync ? 1 : 0);
	gl_initialize();
	gfx_draw_init();
	gfx_set_window_logical_size(config.view_width, config.view_height);
	init_window_size();
	atexit(gfx_fini);
	gfx_clear();
#ifdef XSYS4_IOS
	SDL_AddEventWatch(ios_lifecycle_event_watch, NULL);
	xsystem4_ios_attach_overlay(sdl.window);
#endif
	icon_init();
	gfx_initialized = true;
	return 0;
}

void gfx_fini(void)
{
	glDeleteProgram(default_shader.program);
	SDL_DestroyWindow(sdl.window);
	SDL_FreeFormat(sdl.format);
	SDL_Quit();
}

Texture *gfx_main_surface(void)
{
	return &main_surface;
}

static void main_surface_init(int w, int h)
{
	gfx_delete_texture(&main_surface);

	if (w > max_texture_size)
		w = max_texture_size;
	if (h > max_texture_size)
		h = max_texture_size;
	w = max(1, w);
	h = max(1, h);

	glGenTextures(1, &main_surface.handle);
	glBindTexture(GL_TEXTURE_2D, main_surface.handle);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);

	main_surface.w = w;
	main_surface.h = h;

	glGenFramebuffers(1, &main_surface_fb);
	glBindFramebuffer(GL_FRAMEBUFFER, main_surface_fb);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, main_surface.handle, 0);
	GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (status != GL_FRAMEBUFFER_COMPLETE)
		ERROR("Incomplete main surface framebuffer (status=0x%x, %dx%d)", status, w, h);
}

void gfx_set_window_logical_size(int w, int h)
{
	sdl.w = w;
	sdl.h = h;
	world_view_transform[0][0] = 2.0 / w;
	world_view_transform[1][1] = 2.0 / h;
	gfx_update_screen_scale();
	main_surface_init(w, h);
}

bool gfx_set_fullscreen(bool enable)
{
	uint32_t flags = enable ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0;
	if (SDL_SetWindowFullscreen(sdl.window, flags) < 0) {
		WARNING("Failed to set fullscreen mode: %s", SDL_GetError());
		return false;
	}
	return true;
}

bool gfx_is_fullscreen(void)
{
	return SDL_GetWindowFlags(sdl.window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
}

void gfx_toggle_fullscreen(void)
{
	gfx_set_fullscreen(!gfx_is_fullscreen());
}

void gfx_update_screen_scale(void)
{
	int display_w, display_h;
	SDL_GL_GetDrawableSize(sdl.window, &display_w, &display_h);

	int safe_x = 0, safe_y = 0, safe_w = display_w, safe_h = display_h;
#ifdef XSYS4_IOS
	int inset_top = 0, inset_left = 0, inset_bottom = 0, inset_right = 0;
	xsystem4_ios_get_safe_area_insets(sdl.window, &inset_top, &inset_left, &inset_bottom, &inset_right);
	int horiz_inset = inset_left > inset_right ? inset_left : inset_right;
	safe_x = horiz_inset;
	safe_w = display_w - horiz_inset * 2;
	safe_y = inset_bottom;
	safe_h = display_h - inset_top - inset_bottom;
	if (safe_w <= 0 || safe_h <= 0) {
		safe_x = 0;
		safe_y = 0;
		safe_w = display_w;
		safe_h = display_h;
	}
#endif

	if (safe_w * sdl.h == safe_h * sdl.w) {
		// The aspect ratios are the same, just scale appropriately.
		sdl.viewport.x = safe_x;
		sdl.viewport.y = safe_y;
		sdl.viewport.w = safe_w;
		sdl.viewport.h = safe_h;
		return;
	}

	double logical_aspect = (double)sdl.w / sdl.h;
	double display_aspect = (double)safe_w / safe_h;
	if (logical_aspect > display_aspect) {
		// letterbox
		sdl.viewport.w = safe_w;
		sdl.viewport.h = sdl.h * safe_w / sdl.w;
		sdl.viewport.x = safe_x;
		sdl.viewport.y = safe_y + (safe_h - sdl.viewport.h) / 2;
	} else {
		// pillarbox (side bars)
		sdl.viewport.w = sdl.w * safe_h / sdl.h;
		sdl.viewport.h = safe_h;
		sdl.viewport.x = safe_x + (safe_w - sdl.viewport.w) / 2;
		sdl.viewport.y = safe_y;
	}
}

void gfx_set_wait_vsync(bool wait)
{
	wait_vsync = wait;
	if (gfx_initialized)
		SDL_GL_SetSwapInterval(wait ? 1 : 0);
}

void gfx_set_clear_color(int r, int g, int b, int a)
{
	clear_color.r = max(0, min(255, r));
	clear_color.g = max(0, min(255, g));
	clear_color.b = max(0, min(255, b));
	clear_color.a = max(0, min(255, a));
}

void gfx_clear(void)
{
	glClearColor(clear_color.r / 255.f, clear_color.g / 255.f, clear_color.b / 255.f, clear_color.a / 255.f);
	glClear(GL_COLOR_BUFFER_BIT);
}

static mat4 mw_transform = GLM_MAT4_IDENTITY_INIT;

void gfx_set_view_offset(int x, int y)
{
	glm_mat4_identity(mw_transform);
	if (!x && !y)
		return;
	vec3 off = { (float)x / config.view_width, (float)y / config.view_height, 0 };
	glm_translate(mw_transform, off);
}

float gfx_get_frame_rate(void)
{
	return frame_rate;
}

struct {
	int draw_calls;
	int fbo_binds;
	int tex_inits;
	int parts_renders;
	int parts_texts;
	int parts_text_chars;
	int parts_flats;
	int cproc_builds;
	int pe_set_texts;
	uint64_t scene_render_us;
	uint64_t swap_us;
	uint64_t pe_update_us;
} g_prof = {0};

static void gfx_update_frame_rate_counter(void)
{
	static uint64_t timestamp;
	static int frame_count;

	frame_count++;
	uint64_t current_time = SDL_GetTicks64();
	if (current_time > timestamp + 1000) {
		frame_rate = frame_count * 1000.f / (current_time - timestamp);
		NOTICE("PROF fps=%.1f frames=%d draw=%d fbo=%d tex=%d parts=%d ptext=%d pchars=%d flat=%d cproc=%d settext=%d render_ms=%.1f swap_ms=%.1f pe_ms=%.1f",
		       frame_rate, frame_count,
		       g_prof.draw_calls, g_prof.fbo_binds, g_prof.tex_inits,
		       g_prof.parts_renders, g_prof.parts_texts, g_prof.parts_text_chars,
		       g_prof.parts_flats, g_prof.cproc_builds, g_prof.pe_set_texts,
		       g_prof.scene_render_us / 1000.0, g_prof.swap_us / 1000.0, g_prof.pe_update_us / 1000.0);
		memset(&g_prof, 0, sizeof(g_prof));
		timestamp = current_time;
		frame_count = 0;
	}
}

static const uint8_t *fps_glyph_5x7(char c)
{
	static const uint8_t digits[10][7] = {
		{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // 0
		{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 1
		{0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, // 2
		{0x1F,0x02,0x04,0x06,0x01,0x11,0x0E}, // 3
		{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // 4
		{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // 5
		{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // 6
		{0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // 7
		{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // 8
		{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 9
	};
	static const uint8_t ch_F[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
	static const uint8_t ch_P[7] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
	static const uint8_t ch_S[7] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
	static const uint8_t ch_colon[7] = {0x00,0x04,0x04,0x00,0x04,0x04,0x00};
	static const uint8_t ch_space[7] = {0,0,0,0,0,0,0};
	if (c >= '0' && c <= '9') return digits[c - '0'];
	switch (c) {
	case 'F': return ch_F;
	case 'P': return ch_P;
	case 'S': return ch_S;
	case ':': return ch_colon;
	default:  return ch_space;
	}
}

static void render_fps_overlay(mat4 wv_transform)
{
	enum { FPS_W = 104, FPS_H = 22 };
	static GLuint fps_tex = 0;
	static int last_fps = -1;

	int fps_int = (int)(frame_rate + 0.5f);
	if (fps_int < 0) fps_int = 0;
	if (fps_int > 999) fps_int = 999;

	if (!fps_tex || fps_int != last_fps) {
		uint8_t px[FPS_H][FPS_W][4];
		for (int y = 0; y < FPS_H; y++) {
			for (int x = 0; x < FPS_W; x++) {
				bool border = (x == 0 || y == 0 || x == FPS_W - 1 || y == FPS_H - 1);
				px[y][x][0] = border ? 90 : 12;
				px[y][x][1] = border ? 100 : 12;
				px[y][x][2] = border ? 110 : 18;
				px[y][x][3] = border ? 210 : 185;
			}
		}
		char buf[16];
		snprintf(buf, sizeof(buf), "FPS:%3d", fps_int);
		uint8_t cr = (fps_int >= 45) ? 130 : (fps_int >= 25 ? 255 : 255);
		uint8_t cg = (fps_int >= 45) ? 255 : (fps_int >= 25 ? 220 : 100);
		uint8_t cb = (fps_int >= 45) ? 130 : (fps_int >= 25 ? 80 : 100);

		int ox = 6;
		int oy = 4;
		for (int i = 0; buf[i]; i++) {
			const uint8_t *g = fps_glyph_5x7(buf[i]);
			int gx = ox + i * 13;
			for (int row = 0; row < 7; row++) {
				for (int col = 0; col < 5; col++) {
					if (!(g[row] & (1 << (4 - col))))
						continue;
					for (int dy = 0; dy < 2; dy++) {
						for (int dx = 0; dx < 2; dx++) {
							int py = oy + row * 2 + dy;
							int px_x = gx + col * 2 + dx;
							if (px_x + 1 < FPS_W && py + 1 < FPS_H) {
								px[py + 1][px_x + 1][0] = 0;
								px[py + 1][px_x + 1][1] = 0;
								px[py + 1][px_x + 1][2] = 0;
								px[py + 1][px_x + 1][3] = 255;
							}
							if (px_x < FPS_W && py < FPS_H) {
								px[py][px_x][0] = cr;
								px[py][px_x][1] = cg;
								px[py][px_x][2] = cb;
								px[py][px_x][3] = 255;
							}
						}
					}
				}
			}
		}

		if (!fps_tex) {
			glGenTextures(1, &fps_tex);
			glBindTexture(GL_TEXTURE_2D, fps_tex);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, FPS_W, FPS_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
		} else {
			glBindTexture(GL_TEXTURE_2D, fps_tex);
			glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, FPS_W, FPS_H, GL_RGBA, GL_UNSIGNED_BYTE, px);
		}
		last_fps = fps_int;
	}

	float vw = (float)max(1, config.view_width);
	float vh = (float)max(1, config.view_height);
	mat4 fps_mw = GLM_MAT4_IDENTITY_INIT;
	glm_translate(fps_mw, (vec3){ 8.0f / vw, 8.0f / vh, 0.0f });
	glm_scale(fps_mw, (vec3){ (float)FPS_W / vw, (float)FPS_H / vh, 1.0f });

	struct gfx_render_job fps_job = {
		.shader = &default_shader,
		.shape = GFX_RECTANGLE,
		.texture = fps_tex,
		.world_transform = fps_mw[0],
		.view_transform = wv_transform[0],
		.data = NULL
	};
	glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ZERO);
	gfx_render(&fps_job);
}

void gfx_swap(void)
{
#ifdef XSYS4_IOS
	if (app_in_background)
		return;
#endif
	glBindFramebuffer(GL_FRAMEBUFFER, screen_fb);
	glViewport(sdl.viewport.x, sdl.viewport.y, sdl.viewport.w, sdl.viewport.h);
	gfx_clear();

	static mat4 wv_transform = MAT4(
		2,  0, 0, -1,
		0, -2, 0,  1,
		0,  0, 1,  0,
		0,  0, 0,  1);
	struct gfx_render_job job = {
		.shader = &default_shader,
		.shape = GFX_RECTANGLE,
		.texture = view->handle,
		.world_transform = mw_transform[0],
		.view_transform = wv_transform[0],
		.data = view
	};
	glDisable(GL_BLEND);
	gfx_render(&job);
	glEnable(GL_BLEND);
	render_fps_overlay(wv_transform);

	uint64_t t0 = SDL_GetPerformanceCounter();
	SDL_GL_SwapWindow(sdl.window);
	uint64_t t1 = SDL_GetPerformanceCounter();
	g_prof.swap_us += (t1 - t0) * 1000000ULL / SDL_GetPerformanceFrequency();
	input_end_frame();
	glBindFramebuffer(GL_FRAMEBUFFER, main_surface_fb);
	glViewport(0, 0, sdl.w, sdl.h);

	gfx_update_frame_rate_counter();
}

void gfx_set_view(struct texture *t)
{
	view = t;
}

void gfx_reset_view(void)
{
	view = &main_surface;
}

/*
 * Set up mandatory shader arguments.
 */
extern void parts_batch_end(void);

void gfx_bind_rect_vao(struct shader *s)
{
	glBindVertexArray(sdl.gl.vao);
	glEnableVertexAttribArray(s->vertex_pos);
	glEnableVertexAttribArray(s->vertex_uv);
	glBindBuffer(GL_ARRAY_BUFFER, sdl.gl.vbo);
	glVertexAttribPointer(s->vertex_pos, 4, GL_FLOAT, GL_FALSE, sizeof(struct gfx_vertex), NULL);
	glVertexAttribPointer(s->vertex_uv, 2, GL_FLOAT, GL_FALSE, sizeof(struct gfx_vertex), (void*)offsetof(struct gfx_vertex, u));
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sdl.gl.rect_ibo);
}

void gfx_unbind_rect_vao(struct shader *s)
{
	glDisableVertexAttribArray(s->vertex_pos);
	glDisableVertexAttribArray(s->vertex_uv);
	glBindVertexArray(0);
}

void gfx_prepare_job(struct gfx_render_job *job)
{
	parts_batch_end();
	glUseProgram(job->shader->program);

	glUniformMatrix4fv(job->shader->world_transform, 1, GL_FALSE, job->world_transform);
	glUniformMatrix4fv(job->shader->view_transform, 1, GL_FALSE, job->view_transform);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, job->texture);
	glUniform1i(job->shader->texture, 0);

	if (job->shader->prepare)
		job->shader->prepare(job, job->data);
}

/*
 * Execute a render job set up previously with gfx_prepare_job.
 */
void gfx_run_job(struct gfx_render_job *job)
{
	g_prof.draw_calls++;
	glBindVertexArray(sdl.gl.vao);
	glEnableVertexAttribArray(job->shader->vertex_pos);
	glEnableVertexAttribArray(job->shader->vertex_uv);

	glBindBuffer(GL_ARRAY_BUFFER, job->shape == GFX_QUADRILATERAL ? sdl.gl.quad_vbo : sdl.gl.vbo);
	glVertexAttribPointer(job->shader->vertex_pos, 4, GL_FLOAT, GL_FALSE, sizeof(struct gfx_vertex), NULL);
	glVertexAttribPointer(job->shader->vertex_uv, 2, GL_FLOAT, GL_FALSE, sizeof(struct gfx_vertex), (void*)offsetof(struct gfx_vertex, u));

	switch (job->shape) {
	case GFX_RECTANGLE:
	case GFX_QUADRILATERAL:
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sdl.gl.rect_ibo);
		glDrawElements(GL_TRIANGLE_FAN, 4, GL_UNSIGNED_INT, NULL);
		break;
	case GFX_LINE:
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sdl.gl.line_ibo);
		glDrawElements(GL_LINES, 2, GL_UNSIGNED_INT, NULL);
		break;
	}

	glDisableVertexAttribArray(job->shader->vertex_pos);
	glDisableVertexAttribArray(job->shader->vertex_uv);
	glBindVertexArray(0);
	glUseProgram(0);
}

void gfx_render(struct gfx_render_job *job)
{
	if (!job->shader) {
		job->shader = &default_shader;
		gfx_prepare_job(job);
		gfx_run_job(job);
		job->shader = NULL;
	} else {
		gfx_prepare_job(job);
		gfx_run_job(job);
	}
}

void _gfx_render_texture(struct shader *s, struct texture *t, Rectangle *r, void *data)
{
	if (!t->handle) {
		WARNING("Attempted to render uninitialized texture");
		return;
	}

	mat4 world_transform = WORLD_TRANSFORM(t->w, t->h, r ? r->x : 0, r ? r->y : 0);

	struct gfx_render_job job = {
		.shader = s,
		.shape = GFX_RECTANGLE,
		.texture = t->handle,
		.world_transform = world_transform[0],
		.view_transform = world_view_transform[0],
		.data = data
	};
	gfx_render(&job);
}

void gfx_render_texture(struct texture *t, Rectangle *r)
{
	_gfx_render_texture(&default_shader, t, r, t);
}

void gfx_render_quadrilateral(struct texture *t, struct gfx_vertex vertices[4])
{
	if (!t->handle) {
		WARNING("Attempted to render uninitialized texture");
		return;
	}

	// Normalize the texture coordinates to [0, 1]
	struct gfx_vertex buf[4];
	memcpy(buf, vertices, sizeof(struct gfx_vertex) * 4);
	for (int i = 0; i < 4; i++) {
		buf[i].u /= t->w;
		buf[i].v /= t->h;
	}

	glBindBuffer(GL_ARRAY_BUFFER, sdl.gl.quad_vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(buf), buf, GL_DYNAMIC_DRAW);

	mat4 world_transform = GLM_MAT4_IDENTITY_INIT;
	struct gfx_render_job job = {
		.shader = &default_shader,
		.shape = GFX_QUADRILATERAL,
		.texture = t->handle,
		.world_transform = world_transform[0],
		.view_transform = world_view_transform[0],
		.data = t
	};
	gfx_render(&job);
}

static void init_texture(struct texture *t, int w, int h)
{
	g_prof.tex_inits++;
	glGenTextures(1, &t->handle);
	glBindTexture(GL_TEXTURE_2D, t->handle);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	t->w = w;
	t->h = h;
}

void gfx_init_texture_with_pixels(struct texture *t, int w, int h, void *pixels)
{
	init_texture(t, w, h);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}

void gfx_update_texture_with_pixels(struct texture *t, void *pixels)
{
	glBindTexture(GL_TEXTURE_2D, t->handle);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}

void gfx_init_texture_with_cg(struct texture *t, struct cg *cg)
{
	gfx_init_texture_with_pixels(t, cg->metrics.w, cg->metrics.h, cg->pixels);
}

void gfx_init_texture_rgba(struct texture *t, int w, int h, SDL_Color color)
{
	if (w > max_texture_size) {
		WARNING("Texture width %d exceeds maximum texture size %d", w, max_texture_size);
		w = max_texture_size;
	}
	if (h > max_texture_size) {
		WARNING("Texture height %d exceeds maximum texture size %d", h, max_texture_size);
		h = max_texture_size;
	}
	gfx_init_texture_blank(t, w, h);
	if (w <= 0 || h <= 0)
		return;
	GLuint fbo = gfx_set_framebuffer(GL_DRAW_FRAMEBUFFER, t, 0, 0, w, h);
	glClearColor(color.r / 255.f, color.g / 255.f, color.b / 255.f, color.a / 255.f);
	glClear(GL_COLOR_BUFFER_BIT);
	gfx_reset_framebuffer(GL_DRAW_FRAMEBUFFER, fbo);
}

void gfx_init_texture_rgb(struct texture *t, int w, int h, SDL_Color color)
{
	if (w > max_texture_size) {
		WARNING("Texture width %d exceeds maximum texture size %d", w, max_texture_size);
		w = max_texture_size;
	}
	if (h > max_texture_size) {
		WARNING("Texture height %d exceeds maximum texture size %d", h, max_texture_size);
		h = max_texture_size;
	}
	init_texture(t, w, h);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	if (w <= 0 || h <= 0)
		return;
	GLuint fbo = gfx_set_framebuffer(GL_DRAW_FRAMEBUFFER, t, 0, 0, w, h);
	glClearColor(color.r / 255.f, color.g / 255.f, color.b / 255.f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	gfx_reset_framebuffer(GL_DRAW_FRAMEBUFFER, fbo);
}

void gfx_init_texture_amap(struct texture *t, int w, int h, uint8_t *amap, SDL_Color color)
{
	uint32_t *pixels = xmalloc(sizeof(uint32_t) * w * h);
	for (int i = 0; i < w*h; i++) {
		uint32_t c = SDL_MapRGBA(sdl.format, color.r, color.g, color.b, amap[i]);
		pixels[i] = c;
	}

	gfx_init_texture_with_pixels(t, w, h, pixels);
	free(pixels);
}

void gfx_init_texture_rmap(struct texture *t, int w, int h, uint8_t *rmap)
{
	init_texture(t, w, h);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, rmap);
}

void gfx_init_texture_blank(struct texture *t, int w, int h)
{
	gfx_init_texture_with_pixels(t, w, h, NULL);
}

void gfx_copy_main_surface(struct texture *dst)
{
	init_texture(dst, main_surface.w, main_surface.h);
	glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 0, 0, main_surface.w, main_surface.h, 0);
}

void gfx_delete_texture(struct texture *t)
{
	if (t->handle)
		glDeleteTextures(1, &t->handle);
	t->handle = 0;
}

static void gfx_make_color_renderable(Texture *t)
{
	if (!t || !t->handle || t->w <= 0 || t->h <= 0)
		return;
	glBindTexture(GL_TEXTURE_2D, t->handle);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
}

static GLuint scratch_draw_fbo = 0;
static GLuint scratch_read_fbo = 0;
static bool scratch_draw_in_use = false;
static bool scratch_read_in_use = false;

GLuint gfx_set_framebuffer(GLenum target, Texture *t, int x, int y, int w, int h)
{
	g_prof.fbo_binds++;
	GLuint fbo;
	if (t && !t->handle && w > 0 && h > 0)
		gfx_init_texture_blank(t, w, h);

	if (target == GL_READ_FRAMEBUFFER && !scratch_read_in_use) {
		if (!scratch_read_fbo)
			glGenFramebuffers(1, &scratch_read_fbo);
		fbo = scratch_read_fbo;
		scratch_read_in_use = true;
	} else if ((target == GL_DRAW_FRAMEBUFFER || target == GL_FRAMEBUFFER) && !scratch_draw_in_use) {
		if (!scratch_draw_fbo)
			glGenFramebuffers(1, &scratch_draw_fbo);
		fbo = scratch_draw_fbo;
		scratch_draw_in_use = true;
	} else {
		glGenFramebuffers(1, &fbo);
	}

	glBindFramebuffer(target, fbo);
	if (t && t->handle && t->w > 0 && t->h > 0)
		glFramebufferTexture2D(target, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->handle, 0);
	else
		glFramebufferTexture2D(target, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
	glViewport(x, y, w, h);

	GLenum status = glCheckFramebufferStatus(target);
	if (status != GL_FRAMEBUFFER_COMPLETE && t && t->handle && t->w > 0 && t->h > 0) {
		WARNING("Incomplete framebuffer (status=0x%x, texture=%u, %dx%d); recreating texture",
				status, t->handle, t->w, t->h);
		gfx_make_color_renderable(t);
		glFramebufferTexture2D(target, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->handle, 0);
		status = glCheckFramebufferStatus(target);
	}
	if (status != GL_FRAMEBUFFER_COMPLETE) {
		glBindFramebuffer(target, main_surface_fb);
		if (fbo == scratch_draw_fbo)
			scratch_draw_in_use = false;
		else if (fbo == scratch_read_fbo)
			scratch_read_in_use = false;
		else if (fbo != main_surface_fb)
			glDeleteFramebuffers(1, &fbo);
		ERROR("Incomplete framebuffer (status=0x%x, texture=%u, %dx%d, target=0x%x)",
				status, t ? t->handle : 0, t ? t->w : 0, t ? t->h : 0, target);
	}
	return fbo;
}

void gfx_reset_framebuffer(GLenum target, GLuint fbo)
{
	glBindFramebuffer(target, main_surface_fb);
	if (fbo == scratch_draw_fbo)
		scratch_draw_in_use = false;
	else if (fbo == scratch_read_fbo)
		scratch_read_in_use = false;
	else if (fbo != main_surface_fb)
		glDeleteFramebuffers(1, &fbo);
	glViewport(0, 0, sdl.w, sdl.h);
}

SDL_Color gfx_get_pixel(Texture *t, int x, int y)
{
	GLuint fbo = gfx_set_framebuffer(GL_READ_FRAMEBUFFER, t, 0, 0, t->w, t->h);

	uint8_t pixel[4];
	glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);

	gfx_reset_framebuffer(GL_READ_FRAMEBUFFER, fbo);

	return (SDL_Color) {
		.r = pixel[0],
		.g = pixel[1],
		.b = pixel[2],
		.a = pixel[3],
	};
}

void *gfx_get_pixels(Texture *t)
{
	GLuint fbo = gfx_set_framebuffer(GL_READ_FRAMEBUFFER, t, 0, 0, t->w, t->h);
	void *pixels = xmalloc(t->w * t->h * 4);
	glReadPixels(0, 0, t->w, t->h, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	gfx_reset_framebuffer(GL_READ_FRAMEBUFFER, fbo);
	return pixels;
}

int gfx_save_texture(Texture *t, const char *path, enum cg_type format)
{
	void *pixels = gfx_get_pixels(t);
	struct cg cg = {
		.type = ALCG_UNKNOWN,
		.metrics = {
			.w = t->w,
			.h = t->h,
			.bpp = 24,
			.has_pixel = true,
			.has_alpha = true,
			.pixel_pitch = t->w * 3,
			.alpha_pitch = 1
		},
		.pixels = pixels
	};
	FILE *fp = file_open_utf8(path, "wb");
	if (!fp) {
		WARNING("Failed to open %s: %s", display_utf0(path), strerror(errno));
		free(pixels);
		return 0;
	}
	int r = cg_write(&cg, format, fp);
	fclose(fp);
	free(pixels);
	return r;
}
