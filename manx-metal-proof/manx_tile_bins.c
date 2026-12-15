#include "manx_tile_bins.h"
#include <math.h>
#include <stdlib.h>
static bool valid(const MxFrame *f, const MxTriangle *t) {
    const MxRect r=t->bounds;
    return t->material<f->materials && r.minx>=0 && r.miny>=0 &&
        r.maxx>r.minx && r.maxy>r.miny && (mx_u32)r.maxx<=f->width &&
        (mx_u32)r.maxy<=f->height && isfinite(t->inv_area);
}
void mx_bins_free(MxBins *b){ free(b->offsets);free(b->refs);*b=(MxBins){0}; }
bool mx_bin(const MxFrame *f,const MxTriangle *t,MxBins *b){
    *b=(MxBins){0};
    if(!f->width||f->width>MX_FRAME_MAX_W||!f->height||f->height>MX_FRAME_MAX_H||
       f->pitch<f->width||f->pitch>MX_FRAME_MAX_W||f->triangles>MX_MAX_TRIS||
       f->materials>MX_MAX_TRIS||f->cols!=(f->width+MX_TILE-1)/MX_TILE||
       f->rows!=(f->height+MX_TILE-1)/MX_TILE) return false;
    const unsigned tiles=f->cols*f->rows;
    mx_u32 *count=calloc(tiles+1u,sizeof *count), *offs=malloc((tiles+1u)*sizeof *offs);
    mx_u32 *refs=NULL; unsigned total=0;
    if(!count||!offs)goto fail;
    for(unsigned i=0;i<f->triangles;i++){
        if(!valid(f,&t[i]))goto fail;
        MxRect r=t[i].bounds;
        for(int y=r.miny/MX_TILE;y<=(r.maxy-1)/MX_TILE;y++)
            for(int x=r.minx/MX_TILE;x<=(r.maxx-1)/MX_TILE;x++){
                if(total==MX_MAX_REFS)goto fail;
                ++count[(unsigned)y*f->cols+(unsigned)x];++total;
            }
    }
    offs[0]=0;
    for(unsigned tile=0;tile<tiles;tile++) { offs[tile+1]=offs[tile]+count[tile];count[tile]=offs[tile]; }
    refs=malloc((total?total:1u)*sizeof *refs);
    if(!refs)goto fail;
    for(unsigned i=0;i<f->triangles;i++){
        MxRect r=t[i].bounds;
        for(int y=r.miny/MX_TILE;y<=(r.maxy-1)/MX_TILE;y++)
            for(int x=r.minx/MX_TILE;x<=(r.maxx-1)/MX_TILE;x++)
                refs[count[(unsigned)y*f->cols+(unsigned)x]++]=i;
    }
    free(count);*b=(MxBins){total,offs,refs};return true;
fail:
    free(count);free(offs);free(refs);return false;
}
