#include <metal_stdlib>
using namespace metal;
#include "manx_tile_shared.h"
kernel void manx_tile(
    device const MxFrame *frame [[buffer(0)]],
    device const MxTriangle *tris [[buffer(1)]],
    device const MxMaterial *mats [[buffer(2)]],
    device const uint *offsets [[buffer(3)]],
    device const uint *refs [[buffer(4)]],
    device const uint *textures [[buffer(5)]],
    device const uchar *luma [[buffer(6)]],
    device const ushort *xlat [[buffer(7)]],
    device const uchar *gamma [[buffer(8)]],
    device const uchar *checker [[buffer(9)]],
    device uint *surface [[buffer(10)]],
    device atomic_uint *fault [[buffer(11)]],
    uint2 xy [[thread_position_in_grid]]) {
    const MxFrame f={frame->width,frame->height,frame->pitch,frame->cols,
        frame->rows,frame->triangles,frame->materials,frame->refs};
    if(xy.x>=f.width||xy.y>=f.height)return;
    uint broken=0;
    const uint pixel=mx_pixel(f,xy.x,xy.y,tris,mats,offsets,refs,textures,luma,xlat,gamma,checker,&broken);
    surface[xy.y*f.pitch+xy.x]=pixel;
    if(broken)atomic_store_explicit(fault,1u,memory_order_relaxed);
}
