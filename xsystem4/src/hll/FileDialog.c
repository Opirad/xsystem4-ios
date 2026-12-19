#include "system4/string.h"
#include "vm/page.h"
#include "hll.h"

HLL_WARN_UNIMPLEMENTED(false, bool, FileDialog, OpenLoadDialog,
		struct string **LoadFileName, struct string *TitleName,
		struct string *FolderName, struct page **FilterTitleList,
		struct page **FilterExtendList);
HLL_WARN_UNIMPLEMENTED(false, bool, FileDialog, OpenSaveDialog,
		struct string **SaveFileName, struct string *TitleName,
		struct string *FolderName, struct page **FilterTitleList,
		struct page **FilterExtendList);

HLL_LIBRARY(FileDialog,
	    HLL_EXPORT(OpenLoadDialog, FileDialog_OpenLoadDialog),
	    HLL_EXPORT(OpenSaveDialog, FileDialog_OpenSaveDialog)
	    );
