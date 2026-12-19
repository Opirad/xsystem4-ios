/* Copyright (C) 2019 Nunuhara Cabbage <nunuhara@haniwa.technology>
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

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
#include <malloc.h>
#endif

#ifdef __ANDROID__
#include <android/log.h>
#include <pthread.h>
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
#include <os/log.h>
#define XSYS4_IOS 1
#endif
#endif

#include "system4.h"
#include "system4/utfsjis.h"

bool sys_silent;

void (*sys_error_handler)(const char *msg) = NULL;

#ifdef __ANDROID__
#define SYS_DUMP_KEYS 128
#define SYS_DUMP_KEY_LEN 96
#define SYS_DUMP_MAX_REPEAT 3
#define SYS_DUMP_MAX_LINES 1024

static pthread_mutex_t sys_dump_mutex = PTHREAD_MUTEX_INITIALIZER;
static FILE *sys_dump_fp = NULL;
static bool sys_dump_disabled = false;
static char sys_dump_keys[SYS_DUMP_KEYS][SYS_DUMP_KEY_LEN];
static unsigned char sys_dump_counts[SYS_DUMP_KEYS];
static int sys_dump_nr_keys;
static int sys_dump_lines;

static void sys_dump_open_locked(void)
{
	if (sys_dump_fp || sys_dump_disabled)
		return;
	sys_dump_fp = fopen(SYS_DUMP_PATH, "w");
	if (!sys_dump_fp)
		sys_dump_disabled = true;
}

static bool sys_dump_is_error(int priority)
{
	return priority >= ANDROID_LOG_ERROR;
}

static bool sys_dump_is_interesting(const char *msg)
{
	static const char *const patterns[] = {
		"*ERROR*", "not found", "Not found", "doesn't exist", "does not exist",
		"Failed", "failed", "Cannot", "cannot", "Unimplemented", "unimplemented",
		"Failed to parse", "pattern not found", "Activity: ", "Controller: ",
		"HLL call failed", "stack trace", "framebuffer"
	};
	for (size_t i = 0; i < sizeof(patterns)/sizeof(*patterns); i++) {
		if (strstr(msg, patterns[i]))
			return true;
	}
	return false;
}

static void sys_dump_make_key(char *key, size_t size, const char *msg)
{
	size_t j = 0;
	for (const char *p = msg; *p && *p != '\n' && *p != '\r' && j + 1 < size; p++) {
		unsigned char c = (unsigned char)*p;
		key[j++] = isdigit(c) ? '#' : c;
	}
	key[j] = '\0';
}

static bool sys_dump_allow_locked(int priority, const char *msg)
{
	if (sys_dump_is_error(priority))
		return true;

	char key[SYS_DUMP_KEY_LEN];
	sys_dump_make_key(key, sizeof(key), msg);
	for (int i = 0; i < sys_dump_nr_keys; i++) {
		if (!strcmp(key, sys_dump_keys[i])) {
			if (sys_dump_counts[i] >= SYS_DUMP_MAX_REPEAT)
				return false;
			sys_dump_counts[i]++;
			return sys_dump_is_interesting(msg);
		}
	}
	if (sys_dump_nr_keys < SYS_DUMP_KEYS) {
		strcpy(sys_dump_keys[sys_dump_nr_keys], key);
		sys_dump_counts[sys_dump_nr_keys] = 1;
		sys_dump_nr_keys++;
	}
	return sys_dump_is_interesting(msg);
}

void sys_dump_write_v(int priority, const char *fmt, va_list ap)
{
	if (!sys_dump_is_error(priority)) {
		__android_log_vprint(priority, "xsystem4", fmt, ap);
		return;
	}

	char buf[8192];
	va_list copy;
	va_copy(copy, ap);
	int len = vsnprintf(buf, sizeof(buf), fmt, copy);
	va_end(copy);
	if (len < 0)
		return;
	if (len >= (int)sizeof(buf))
		len = sizeof(buf) - 1;
	if (len > 0 && buf[len - 1] != '\n') {
		buf[len++] = '\n';
		buf[len] = '\0';
	} else {
		buf[len] = '\0';
	}

	__android_log_print(priority, "xsystem4", "%s", buf);
	pthread_mutex_lock(&sys_dump_mutex);
	if (sys_dump_lines < SYS_DUMP_MAX_LINES) {
		sys_dump_open_locked();
		if (sys_dump_fp) {
			fwrite(buf, 1, len, sys_dump_fp);
			fflush(sys_dump_fp);
			sys_dump_lines++;
		}
	}
	pthread_mutex_unlock(&sys_dump_mutex);
}

void sys_dump_write(int priority, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	sys_dump_write_v(priority, fmt, ap);
	va_end(ap);
}

void sys_dump_logcat(int priority, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	__android_log_vprint(priority, "xsystem4", fmt, ap);
	va_end(ap);
}

void sys_dump_event(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	sys_dump_write_v(ANDROID_LOG_INFO, fmt, ap);
	va_end(ap);
}

FILE *sys_dump_file(void)
{
	pthread_mutex_lock(&sys_dump_mutex);
	sys_dump_open_locked();
	FILE *fp = sys_dump_fp;
	pthread_mutex_unlock(&sys_dump_mutex);
	return fp;
}

void sys_dump_flush_close(void)
{
	pthread_mutex_lock(&sys_dump_mutex);
	if (sys_dump_fp) {
		fflush(sys_dump_fp);
		fclose(sys_dump_fp);
		sys_dump_fp = NULL;
	}
	pthread_mutex_unlock(&sys_dump_mutex);
}
#endif

mem_alloc void *_xmalloc(size_t size, const char *func)
{
	void *ptr = malloc(size);
	if (!ptr) {
		sys_error("*ERROR*(%s): Out of memory\n", func);
	}
	return ptr;
}

mem_alloc void *_xcalloc(size_t nmemb, size_t size, const char *func)
{
	void *ptr = calloc(nmemb, size);
	if (!ptr) {
		sys_error("*ERROR*(%s): Out of memory\n", func);
	}
	return ptr;
}

mem_alloc void *_xrealloc(void *ptr, size_t size, const char *func)
{
	ptr = realloc(ptr, size);
	if (!ptr) {
		sys_error("*ERROR*(%s): Out of memory\n", func);
	}
	return ptr;
}

mem_alloc void *_xcalloc_aligned(size_t alignment, size_t size, const char *func)
{
	void *ptr;
#ifdef _WIN32
	// aligned_alloc is C11, but not supported by MSVC's C runtime library.
	ptr = _aligned_malloc(size, alignment);
#elif defined(__ANDROID__) || defined(__APPLE__)
	// aligned_alloc requires Android 9.0 or later, and strict size-multiple on Apple.
	if (posix_memalign(&ptr, alignment, size) != 0)
		ptr = NULL;
#else
	ptr = aligned_alloc(alignment, size);
#endif
	if (!ptr) {
		sys_error("*ERROR*(%s): Out of memory\n", func);
	}
	memset(ptr, 0, size);
	return ptr;
}

void xfree_aligned(void *ptr)
{
#ifdef _WIN32
	_aligned_free(ptr);
#else
	free(ptr);
#endif
}

mem_alloc char *_xstrdup(const char *in, const char *func)
{
	char *out = strdup(in);
	if (!out) {
		sys_error("*ERROR*(%s): Out of memory\n", func);
	}
	return out;
}

mem_alloc void *xrealloc_array(void *dst, size_t old_nmemb, size_t new_nmemb, size_t size)
{
	dst = xrealloc(dst, new_nmemb * size);
	if (new_nmemb > old_nmemb)
		memset((char*)dst + old_nmemb*size, 0, (new_nmemb - old_nmemb) * size);
	return dst;
}

_Noreturn void sys_verror(const char *fmt, va_list ap)
{
	if (sys_error_handler) {
		char msg[4096];
		va_list copy;
		va_copy(copy, ap);
		vsnprintf(msg, sizeof(msg), fmt, copy);
		va_end(copy);
		sys_error_handler(msg);
	}
#ifdef __ANDROID__
	va_list copy;
	va_copy(copy, ap);
	sys_dump_write_v(ANDROID_LOG_FATAL, fmt, copy);
	va_end(copy);
#elif defined(XSYS4_IOS)
	char buf[2048];
	va_list copy;
	va_copy(copy, ap);
	vsnprintf(buf, sizeof(buf), fmt, copy);
	va_end(copy);
	os_log_with_type(OS_LOG_DEFAULT, OS_LOG_TYPE_FAULT, "%{public}s", buf);
	vfprintf(stderr, fmt, ap);
#else
	vfprintf(stderr, fmt, ap);
#endif
	sys_exit(1);
}

_Noreturn void sys_error(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	sys_verror(fmt, ap);
}

void sys_vwarning(const char *fmt, va_list ap)
{
#ifdef __ANDROID__
	sys_dump_write_v(ANDROID_LOG_WARN, fmt, ap);
#elif defined(XSYS4_IOS)
	char buf[2048];
	va_list copy;
	va_copy(copy, ap);
	vsnprintf(buf, sizeof(buf), fmt, copy);
	va_end(copy);
	os_log_with_type(OS_LOG_DEFAULT, OS_LOG_TYPE_ERROR, "%{public}s", buf);
	vfprintf(stderr, fmt, ap);
#else
	vfprintf(stderr, fmt, ap);
#endif
}

void sys_warning(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	sys_vwarning(fmt, ap);
	va_end(ap);
}

void sys_vmessage(const char *fmt, va_list ap)
{
	if (sys_silent)
		return;
#ifdef __ANDROID__
	sys_dump_write_v(ANDROID_LOG_INFO, fmt, ap);
#elif defined(XSYS4_IOS)
	char buf[2048];
	va_list copy;
	va_copy(copy, ap);
	vsnprintf(buf, sizeof(buf), fmt, copy);
	va_end(copy);
	os_log_with_type(OS_LOG_DEFAULT, OS_LOG_TYPE_INFO, "%{public}s", buf);
	vprintf(fmt, ap);
#else
	vprintf(fmt, ap);
#endif
	fflush(stdout);
}

void sys_message(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	sys_vmessage(fmt, ap);
	va_end(ap);
}

_Noreturn void sys_exit(int code)
{
	sys_dump_flush_close();
	exit(code);
}
