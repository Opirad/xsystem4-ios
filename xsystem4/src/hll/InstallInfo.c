#include "system4/string.h"
#include "hll.h"

static bool InstallInfo_IsInstalledGame(possibly_unused struct string *game_name)
{
	return true;
}

static int InstallInfo_GetInstallMediaType(void)
{
	return 1;
}

HLL_LIBRARY(InstallInfo,
	    HLL_EXPORT(IsInstalledGame, InstallInfo_IsInstalledGame),
	    HLL_EXPORT(GetInstallMediaType, InstallInfo_GetInstallMediaType)
	    );
