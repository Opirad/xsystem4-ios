/* Copyright (C) 2025 kichikuou <KichikuouChrome@gmail.com>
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

#include "system4/string.h"
#include "system4/utfsjis.h"
#include "hll.h"

HLL_WARN_UNIMPLEMENTED(false, bool, HTTPDownloader, Get, struct string *pIURL);
HLL_WARN_UNIMPLEMENTED(false, bool, HTTPDownloader, Post, struct string *pIURL, struct string *pIParam);
HLL_QUIET_UNIMPLEMENTED(false, bool, HTTPDownloader, IsRun);
HLL_QUIET_UNIMPLEMENTED( , void, HTTPDownloader, Stop);
HLL_QUIET_UNIMPLEMENTED(0, int, HTTPDownloader, GetReadSize);
HLL_QUIET_UNIMPLEMENTED(false, bool, HTTPDownloader, ReadString, struct string **pIString);
HLL_QUIET_UNIMPLEMENTED(false, bool, HTTPDownloader, ReadStringUTF8ToSJIS, struct string **pIString);

static bool HTTPDownloader_UTF8ToSJIS(struct string **s)
{
	if (!s || !*s)
		return false;
	char *sjis = utf2sjis((*s)->text, 0);
	free_string(*s);
	*s = cstr_to_string(sjis);
	free(sjis);
	return true;
}

static bool HTTPDownloader_SJISToUTF8(struct string **s)
{
	if (!s || !*s)
		return false;
	char *utf = sjis2utf((*s)->text, 0);
	free_string(*s);
	*s = cstr_to_string(utf);
	free(utf);
	return true;
}

HLL_QUIET_UNIMPLEMENTED(false, bool, HTTPDownloader, EncodeString, struct string **pIString);
HLL_QUIET_UNIMPLEMENTED(false, bool, HTTPDownloader, DecodeString, struct string **pIString);

HLL_LIBRARY(HTTPDownloader,
	    HLL_EXPORT(Get, HTTPDownloader_Get),
	    HLL_EXPORT(Post, HTTPDownloader_Post),
	    HLL_EXPORT(IsRun, HTTPDownloader_IsRun),
	    HLL_EXPORT(Stop, HTTPDownloader_Stop),
	    HLL_EXPORT(GetReadSize, HTTPDownloader_GetReadSize),
	    HLL_EXPORT(ReadString, HTTPDownloader_ReadString),
	    HLL_EXPORT(ReadStringUTF8ToSJIS, HTTPDownloader_ReadStringUTF8ToSJIS),
	    HLL_EXPORT(UTF8ToSJIS, HTTPDownloader_UTF8ToSJIS),
	    HLL_EXPORT(SJISToUTF8, HTTPDownloader_SJISToUTF8),
	    HLL_EXPORT(EncodeString, HTTPDownloader_EncodeString),
	    HLL_EXPORT(DecodeString, HTTPDownloader_DecodeString)
	    );
