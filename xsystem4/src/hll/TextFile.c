#include <stdio.h>
#include <stdlib.h>

#include "system4/file.h"
#include "system4/string.h"
#include "xsystem4.h"
#include "hll.h"

static FILE *tf_fp = NULL;

static bool TextFile_Create(struct string *file_name)
{
	if (tf_fp) {
		fclose(tf_fp);
		tf_fp = NULL;
	}
	if (!file_name)
		return false;
	char *path = unix_path(file_name->text);
	tf_fp = file_open_utf8(path, "wb");
	free(path);
	return tf_fp != NULL;
}

static bool TextFile_Close(void)
{
	if (!tf_fp)
		return false;
	fclose(tf_fp);
	tf_fp = NULL;
	return true;
}

static bool TextFile_Write(struct string *text)
{
	if (!tf_fp || !text)
		return false;
	return fwrite(text->text, 1, text->size, tf_fp) == (size_t)text->size;
}

static bool TextFile_ReadAll(struct string *file_name, struct string **out)
{
	if (!file_name || !out)
		return false;
	char *path = unix_path(file_name->text);
	size_t len = 0;
	uint8_t *buf = file_read(path, &len);
	free(path);
	if (!buf)
		return false;
	if (*out)
		free_string(*out);
	*out = make_string((const char *)buf, len);
	free(buf);
	return true;
}

HLL_LIBRARY(TextFile,
	    HLL_EXPORT(Create, TextFile_Create),
	    HLL_EXPORT(Close, TextFile_Close),
	    HLL_EXPORT(Write, TextFile_Write),
	    HLL_EXPORT(ReadAll, TextFile_ReadAll)
	    );
