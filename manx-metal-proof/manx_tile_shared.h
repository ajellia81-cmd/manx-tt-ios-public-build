#ifndef MANX_TILE_SHARED_H
#define MANX_TILE_SHARED_H
#include "manx_tile_types.h"
#ifdef __METAL_VERSION__
#define MX_DEV device
#define MX_THR thread
#define MX_CONST constant
#define mx_bits(x) as_type<uint>(x)
#define mx_intbits(x) as_type<int>(x)
#else
#include <math.h>
#include <string.h>
#define MX_DEV
#define MX_THR
#define MX_CONST static const
static inline mx_u32 mx_bits(float f){mx_u32 u;memcpy(&u,&f,4);return u;}
static inline mx_i32 mx_intbits(mx_u32 u){mx_i32 i;memcpy(&i,&u,4);return i;}
#endif

MX_CONST mx_u8 mx_log_table[128] = {
          0,   2,   5,   8,  11,  14,  16,  19,  22,  25,  27,  30,  33,  35,  38,  40,
         43,  46,  48,  51,  53,  56,  58,  61,  63,  65,  68,  70,  73,  75,  77,  80,
         82,  84,  87,  89,  91,  93,  96,  98, 100, 102, 104, 106, 109, 111, 113, 115,
        117, 119, 121, 123, 125, 127, 129, 132, 134, 136, 138, 140, 141, 143, 145, 147,
        149, 151, 153, 155, 157, 159, 161, 162, 164, 166, 168, 170, 172, 173, 175, 177,
        179, 181, 182, 184, 186, 188, 189, 191, 193, 194, 196, 198, 200, 201, 203, 205,
        206, 208, 209, 211, 213, 214, 216, 218, 219, 221, 222, 224, 225, 227, 229, 230,
        232, 233, 235, 236, 238, 239, 241, 242, 244, 245, 247, 248, 250, 251, 253, 254
};
static inline mx_i32 mx_log2(float value) {
    mx_u32 v=mx_bits(value)>>16;
    return ((mx_i32)(v>>7)-127)*256+mx_log_table[v&127u];
}
static inline mx_u32 mx_lerp(mx_u32 a,mx_u32 b,mx_u32 t) {
    return (a+(((b-a)*t)>>8))&0x00ff00ffu;
}
static inline mx_u32 mx_texel(mx_u32 bx,mx_u32 by,mx_u32 x,mx_u32 y,
                              MX_DEV const mx_u32 *sheet,MX_THR mx_u32 *fault) {
    mx_u32 x2=bx+x,y2=by+y;
    if(x2>=1024u){x2-=1024u;y2^=1024u;}
    mx_u32 off=(y2/2u)*512u+x2/2u;
    if(off/2u>=MX_TEX_WORDS){*fault=1;return 0;}
    mx_u32 v=sheet[off/2u];
    if(off&1u)v>>=16;
    if(!(y&1u))v>>=8;
    if(!(x&1u))v>>=4;
    return (v&15u)<<4;
}
static inline mx_u32 mx_filter(MX_DEV const MxMaterial *m,mx_i32 level,mx_i32 u,mx_i32 v,
                               MX_DEV const mx_u32 *textures,MX_THR mx_u32 *fault){
    mx_u32 tw,th,tx,ty,bank;
    if(level<0){
        tw=th=128;tx=m->utexx;ty=m->utexy;bank=m->even_bank^1u;
        const unsigned shift=1u<<m->utexminlod;
        /* Spell v0.11's two's-complement left shift without signed UB. */
        u=mx_intbits((mx_u32)u<<shift);v=mx_intbits((mx_u32)v<<shift);
    }else{
        tw=m->texwidth>>level;th=m->texheight>>level;
        tx=((m->texx-2048u)>>level)&2047u;ty=((m->texy-1024u)>>level)&1023u;
        bank=m->even_bank^((mx_u32)level&1u);
        u>>=level;v>>=level;
    }
    if(tw<2||th<2||tw>4096||th>4096||bank>1){*fault=1;return 0;}
    if((m->flags&MX_MIRROR_X)&&(u&(mx_i32)(tw<<8)))u=~u;
    if((m->flags&MX_MIRROR_Y)&&(v&(mx_i32)(th<<8)))v=~v;
    u=mx_intbits((mx_u32)u-128u);v=mx_intbits((mx_u32)v-128u);
    mx_u32 uf=(mx_u32)u&255u,vf=(mx_u32)v&255u;
    mx_u32 u0=(mx_u32)(u>>8)&(tw-1u),v0=(mx_u32)(v>>8)&(th-1u);
    mx_u32 u1=(u0+1u)&(tw-1u),v1=(v0+1u)&(th-1u);
    if(!(m->flags&MX_WRAP_X)&&u1==0){
        if(uf>=128){u0=u1;++u1;uf=0;}else{u1=u0;--u0;uf=256;}
    }
    if(!(m->flags&MX_WRAP_Y)&&v1==0){
        if(vf>=128){v0=0;++v1;vf=0;}else{v1=v0;--v0;vf=256;}
    }
    MX_DEV const mx_u32 *sheet=textures+bank*MX_TEX_WORDS;
    mx_u32 a=mx_texel(tx,ty,u0,v0,sheet,fault),b=mx_texel(tx,ty,u1,v0,sheet,fault);
    mx_u32 c=mx_texel(tx,ty,u0,v1,sheet,fault),d=mx_texel(tx,ty,u1,v1,sheet,fault);
    if(m->flags&MX_TRANSLUCENT){
        if(a!=240)a|=0x00800000u;
        if(b!=240)b|=0x00800000u;
        if(c!=240)c|=0x00800000u;
        if(d!=240)d|=0x00800000u;
        if(a==240)a=b&255u;
        if(b==240)b=a&255u;
        if(c==240)c=d&255u;
        if(d==240)d=c&255u;
    }
    a=mx_lerp(a,b,uf);c=mx_lerp(c,d,uf);
    if(m->flags&MX_TRANSLUCENT){if(a==240)a=c&255u;if(c==240)c=a&255u;}
    return mx_lerp(a,c,vf);
}
static inline mx_u32 mx_color(MX_DEV const MxMaterial *m,mx_u32 l,
                              MX_DEV const mx_u16 *xlat,MX_DEV const mx_u8 *gamma){
    if(l>63)l=63;
    return 0xff000000u | ((mx_u32)gamma[xlat[m->ramp_r+l]&255u]<<16) |
        ((mx_u32)gamma[xlat[m->ramp_g+l]&255u]<<8) | gamma[xlat[m->ramp_b+l]&255u];
}
static inline mx_u32 mx_pixel(
    MxFrame f, mx_u32 x,mx_u32 y,
    MX_DEV const MxTriangle *tri,MX_DEV const MxMaterial *mat,
    MX_DEV const mx_u32 *offsets,MX_DEV const mx_u32 *refs,
    MX_DEV const mx_u32 *textures,MX_DEV const mx_u8 *luma,
    MX_DEV const mx_u16 *xlat,MX_DEV const mx_u8 *gamma,
    MX_DEV const mx_u8 *checker,MX_THR mx_u32 *fault) {
    const mx_u32 tile=(y/MX_TILE)*f.cols+x/MX_TILE;
    const mx_u32 begin=offsets[tile],end=offsets[tile+1];
    if(begin>end||end>f.refs){*fault=1;return 0;}
    for(mx_u32 i=begin;i<end;i++){
        if(refs[i]>=f.triangles){*fault=1;return 0;}
        MX_DEV const MxTriangle *t=tri+refs[i];
        if((mx_i32)x<t->bounds.minx||(mx_i32)x>=t->bounds.maxx||
           (mx_i32)y<t->bounds.miny||(mx_i32)y>=t->bounds.maxy)continue;
        if(t->material>=f.materials){*fault=1;return 0;}
        const MxVertex a={t->p[0].x,t->p[0].y,t->p[0].pz,t->p[0].pu,t->p[0].pv};
        const MxVertex b={t->p[1].x,t->p[1].y,t->p[1].pz,t->p[1].pu,t->p[1].pv};
        const MxVertex c={t->p[2].x,t->p[2].y,t->p[2].pz,t->p[2].pu,t->p[2].pv};
        const float px=(float)x+0.5f,py=(float)y+0.5f;
        const float w1=((px-a.x)*(c.y-a.y)-(py-a.y)*(c.x-a.x))*t->inv_area;
        const float w2=((b.x-a.x)*(py-a.y)-(b.y-a.y)*(px-a.x))*t->inv_area;
        if(w1<0||w2<0||w1+w2>1.0f)continue;
        MX_DEV const MxMaterial *m=mat+t->material;
        if((m->flags&MX_CHECKER)&&!((checker[x]^checker[f.width+y])&1u))continue;
        if(m->ramp_r>=MX_XLAT_WORDS-63||m->ramp_g>=MX_XLAT_WORDS-63||m->ramp_b>=MX_XLAT_WORDS-63||
           m->max_level<0||m->max_level>11||m->utexminlod>3||m->texlod<-32768||m->texlod>32767||
           m->poly_luma>255){*fault=1;return 0;}
        if(!(m->flags&MX_TEXTURED)){
            if(m->flags&MX_TRANSLUCENT)continue;
            return mx_color(m,m->poly_luma>>2,xlat,gamma);
        }
        float w0=1.0f-w1-w2;
        float ooz=w0*a.pz+w1*b.pz+w2*c.pz;
        if(ooz<=0)continue;
        float z=1.0f/ooz;
        float uoz=w0*a.pu+w1*b.pu+w2*c.pu;
        float voz=w0*a.pv+w1*b.pv+w2*c.pv;
        float uf=uoz*z*256.0f,vf=voz*z*256.0f;
        if(!isfinite(z)||!(uf>=-2147483648.0f&&uf<2147483648.0f)||
           !(vf>=-2147483648.0f&&vf<2147483648.0f)){*fault=1;return 0;}
        mx_i32 mml=-m->texlod+mx_log2(z),level=mml>>7;
        if(level<0)level=0;
        if(level>m->max_level)level=m->max_level;
        const mx_i32 u=(mx_i32)uf,v=(mx_i32)vf;
        mx_u32 intensity=mx_filter(m,level,u,v,textures,fault);
        if(mml>0&&level<m->max_level)
            intensity=mx_lerp(intensity,mx_filter(m,level+1,u,v,textures,fault),(mx_u32)((mml&127)<<1));
        else if((m->flags&MX_MICRO)&&mml<0){
            mx_i32 frac=(-mml)>>m->utexminlod;
            if(frac>127)frac=127;
            intensity=mx_lerp(intensity,mx_filter(m,-1,u,v,textures,fault),(mx_u32)frac);
        }
        if(*fault)return 0;
        if(m->flags&MX_TRANSLUCENT){
            if(intensity<0x00400000u)continue;
            intensity&=255u;
        }
        const mx_u32 light=(mx_u32)luma[(m->lumabase+(intensity>>1))&0x7fffu]*m->poly_luma/256u;
        return mx_color(m,light,xlat,gamma);
    }
    return 0;
}
#endif
