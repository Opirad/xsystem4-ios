#include <stdlib.h>
#include <SDL.h>

#include "system4/string.h"
#include "system4/utfsjis.h"
#include "hll.h"

static void Clipboard_SetText(struct string *text)
{
	if (!text)
		return;
	char *utf = sjis2utf(text->text, 0);
	SDL_SetClipboardText(utf);
	free(utf);
}

static void Clipboard_GetText(struct string **out)
{
	if (!out)
		return;
	if (*out)
		free_string(*out);
	char *utf = SDL_GetClipboardText();
	if (utf) {
		char *sjis = utf2sjis(utf, 0);
		*out = cstr_to_string(sjis);
		free(sjis);
		SDL_free(utf);
	} else {
		*out = make_string("", 0);
	}
}

HLL_LIBRARY(Clipboard,
	    HLL_EXPORT(SetText, Clipboard_SetText),
	    HLL_EXPORT(GetText, Clipboard_GetText)
	    );
