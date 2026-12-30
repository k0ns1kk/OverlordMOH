// Interface images and fonts that are part of the program itself

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// -1 if there is no such asset
int      UI_AssetSize(const char *name);
qboolean UI_ReadAsset(const char *name, void *buffer);

#ifdef __cplusplus
}
#endif
