#ifndef MANX_TILE_TYPES_H
#define MANX_TILE_TYPES_H
#ifdef __METAL_VERSION__
typedef uint mx_u32;
typedef int mx_i32;
typedef ushort mx_u16;
typedef uchar mx_u8;
#else
#include <stdint.h>
typedef uint32_t mx_u32;
typedef int32_t mx_i32;
typedef uint16_t mx_u16;
typedef uint8_t mx_u8;
#endif

enum { MX_TILE = 16, MX_FRAME_MAX_W = 3072, MX_FRAME_MAX_H = 1440,
       MX_MAX_TRIS = 196608, MX_MAX_REFS = 2097152, MX_TEX_WORDS = 524288,
       MX_LUMA_BYTES = 32768, MX_XLAT_WORDS = 24576, MX_GAMMA_BYTES = 256 };
enum { MX_TEXTURED=1, MX_TRANSLUCENT=2, MX_CHECKER=4, MX_WRAP_X=8,
       MX_WRAP_Y=16, MX_MIRROR_X=32, MX_MIRROR_Y=64, MX_MICRO=128 };
typedef struct { float x,y,pz,pu,pv; } MxVertex;
typedef struct { mx_i32 minx,miny,maxx,maxy; } MxRect;
typedef struct {
    MxVertex p[3]; MxRect bounds;
    float inv_area;
    mx_u32 material;
} MxTriangle;
typedef struct {
    mx_u32 flags, poly_luma, lumabase, ramp_r, ramp_g, ramp_b;
    mx_u32 even_bank, texx, texy, texwidth, texheight;
    mx_i32 texlod, max_level;
    mx_u32 utexminlod, utexx, utexy;
} MxMaterial;
typedef struct {
    mx_u32 width, height, pitch, cols, rows, triangles, materials, refs;
} MxFrame;
#ifndef __METAL_VERSION__
_Static_assert(sizeof(MxVertex)==20, "GPU vertex stride");
_Static_assert(sizeof(MxTriangle)==84, "GPU triangle stride");
_Static_assert(sizeof(MxMaterial)==64, "GPU material stride");
_Static_assert(sizeof(MxFrame)==32, "GPU frame stride");
#endif
#endif
