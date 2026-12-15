#ifndef MANX_TILE_BINS_H
#define MANX_TILE_BINS_H
#include "manx_tile_types.h"
#include <stdbool.h>
typedef struct { mx_u32 count; mx_u32 *offsets,*refs; } MxBins;
/* Triangles arrive in exact first-winner order, with CPU-clipped exclusive bounds. */
bool mx_bin(const MxFrame *,const MxTriangle *,MxBins *);
void mx_bins_free(MxBins *);
#endif
