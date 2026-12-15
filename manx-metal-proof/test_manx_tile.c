#define MANX_TEST_NATIVE_TEXTURE_CACHE 1
#include "fixture_geometry.inc"
#include "manx_tile_bins.h"
#include "manx_tile_shared.h"
#include <assert.h>
#include <float.h>
#include <inttypes.h>
#include <time.h>

enum { Limit = 2000 };
typedef struct {
    vertex_t vertices[3];
    int16_t vp[4];
    shading_t shade;
} Fixture;
static Fixture fixture[Limit];
static MxTriangle tris[Limit];
static MxMaterial mats[Limit];
static unsigned n;
static uint32_t textures[2*MX_TEX_WORDS];
static uint8_t decoded[2][4*1024*1024];
static uint8_t light[MX_LUMA_BYTES], gamma_table[MX_GAMMA_BYTES], checker[MX_FRAME_MAX_W+MX_FRAME_MAX_H];
static uint16_t xlat[MX_XLAT_WORDS];
static unsigned rng=71;
static int crtc_x,crtc_y;
void video_get_crtc_offsets(int *x,int *y){if(x)*x=crtc_x;if(y)*y=crtc_y;}
static unsigned rand16(void){rng=rng*1664525u+1013904223u;return rng>>16;}
static double clocktime(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static void append(Fixture f) {
    assert(n<Limit);
    const float s=s_render_scale,o=s_render_x_origin;
    MxTriangle t={0}; t.material=n;
    for(unsigned i=0;i<3;i++){
        vertex_t a=f.vertices[i];
        t.p[i]=(MxVertex){a.x*s+o,a.y*s,a.pz,a.pu,a.pv};
        if(!isfinite(t.p[i].x)||!isfinite(t.p[i].y))return;
    }
    const MxVertex a=t.p[0],b=t.p[1],c=t.p[2];
    t.bounds=(MxRect){
        (int)floorf(fmaxf(0,fminf((float)s_render_width,fminf(fminf(a.x,b.x),c.x)))),
        (int)floorf(fmaxf(0,fminf((float)s_render_height,fminf(fminf(a.y,b.y),c.y)))),
        (int)ceilf(fmaxf(0,fminf((float)s_render_width,fmaxf(fmaxf(a.x,b.x),c.x)))),
        (int)ceilf(fmaxf(0,fminf((float)s_render_height,fmaxf(fmaxf(a.y,b.y),c.y))))};
    int vx0=f.vp[0]+crtc_x,vx1=f.vp[2]+crtc_x+1;
    int vy0=(384-f.vp[3])+crtc_y,vy1=(384-f.vp[1])+crtc_y+1;
    if(!(s_wide_parsed&&vx0<=8&&vx1>=FB_WIDTH-7)){
        vx0=(int)ceilf((vx0+s_render_side_pad)*s+o-0.5f);
        vx1=(int)ceilf((vx1+s_render_side_pad)*s+o-0.5f);
        if(t.bounds.minx<vx0)t.bounds.minx=vx0;
        if(t.bounds.maxx>vx1)t.bounds.maxx=vx1;
    }
    vy0=(int)ceilf(vy0*s-0.5f);vy1=(int)ceilf(vy1*s-0.5f);
    if(t.bounds.miny<vy0)t.bounds.miny=vy0;
    if(t.bounds.maxy>vy1)t.bounds.maxy=vy1;
    const float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
    if(t.bounds.minx>=t.bounds.maxx||t.bounds.miny>=t.bounds.maxy||
       !(fabsf(area)>1e-6f)||(!f.shade.textured&&f.shade.translucent))return;
    t.inv_area=1.0f/area;
    shading_t sh=f.shade;
    const unsigned bank=sh.sheet[0]==textures?0:1;
    mats[n]=(MxMaterial){
        (sh.textured?MX_TEXTURED:0)|(sh.translucent?MX_TRANSLUCENT:0)|(sh.checker?MX_CHECKER:0)|
        (sh.wrapx?MX_WRAP_X:0)|(sh.wrapy?MX_WRAP_Y:0)|
        (sh.mirrorx?MX_MIRROR_X:0)|(sh.mirrory?MX_MIRROR_Y:0)|(sh.utex?MX_MICRO:0),
        sh.poly_luma,sh.lumabase,(mx_u32)(sh.ramp_r-xlat),(mx_u32)(sh.ramp_g-xlat),(mx_u32)(sh.ramp_b-xlat),
        bank,sh.texx,sh.texy,sh.texwidth,sh.texheight,sh.texlod,sh.max_level,sh.utexminlod,sh.utexx,sh.utexy};
    tris[n]=t;fixture[n++]=f;
}
static void make(unsigned id,float x,float y,float w,float h,unsigned variant){
    const unsigned bank=variant&1;
    const bool broad_mip=variant%5==3;
    shading_t sh={.ramp_r=xlat+((id&31)<<8),.ramp_g=xlat+0x2000+(((id+8)&31)<<8),
        .ramp_b=xlat+0x4000+(((id+17)&31)<<8),.poly_luma=90+(id&127),.lumaram=light,
        .lumabase=(id&255)<<7,.textured=(variant&3)!=0,.translucent=!!(variant&4),
        .checker=!!(variant&8),.texwidth=broad_mip?256:32,.texheight=broad_mip?256:32,
        .sheet={textures+bank*MX_TEX_WORDS,textures+(bank^1)*MX_TEX_WORDS},
        .decoded={decoded[bank],decoded[bank^1]},.texx=(id%24)*32,.texy=(id%16)*32,
        .wrapx=!!(variant&16),.wrapy=!(variant&32),.mirrorx=!(variant&16),.mirrory=!!(variant&32),
        .max_level=broad_mip?7:4,.texlod=(variant&64)?780:(int)(variant%7)*65-70,
        .utex=!!(variant&64),.utexminlod=id&3,.utexx=(id&3)*128,.utexy=((id>>3)&3)*128};
    float dep=broad_mip?0.10f:0.32f;
    Fixture f={.vertices={{x,y,dep,-1.2f,0.1f},{x+w,y+4,dep*.5f,6.3f,-3.5f},
        {x+w*.65f,y+h,dep*.8f,-0.3f,7.8f}},
       .vp={id%11?0:18, id%19?0:13,id%11?495:469,id%19?384:371},.shade=sh};
    append(f);
    if(id%7==1){
      vertex_t b=f.vertices[0],c=f.vertices[2];f.vertices[0]=c;f.vertices[1]=b;
      f.vertices[2]=(vertex_t){x+0.3f,y+h*.72f,dep*.7f,3.6f,-4.0f};append(f);
    }
}
static void init_tables(void){
    for(unsigned b=0;b<2;b++)for(unsigned i=0;i<MX_TEX_WORDS;i++){
        unsigned p=0x1234567u*(i+(b?1313u:5u)); textures[b*MX_TEX_WORDS+i]=p;
        unsigned off=(i>>8)*2048+(i&255)*4;
        for(unsigned yy=0;yy<2;yy++)for(unsigned xx=0;xx<4;xx++){
            const unsigned shift=(xx&2)*8+(1-(yy&1))*8+(1-(xx&1))*4;
            decoded[b][off+yy*1024+xx]=(uint8_t)(((p>>shift)&15)*16);
        }
    }
    for(unsigned i=0;i<MX_LUMA_BYTES;i++)light[i]=(uint8_t)(37*i+(i>>5));
    for(unsigned i=0;i<MX_XLAT_WORDS;i++)xlat[i]=(uint16_t)(68+(i*13)%177);
    build_gamma_table();memcpy(gamma_table,geo_get_gamma(),sizeof gamma_table);
}
static void legacy_draw(unsigned i,int y0,int y1){
    Fixture *p=&fixture[i];
    fill_triangle(p->vertices,p->vertices+1,p->vertices+2,&p->shade,p->vp,y0,y1);
}
static void save(const char *path, MxFrame f, const MxBins *b, const uint32_t *pixels) {
    const char magic[8]={'M','X','T','I','L','E','1',0};
    FILE *out=fopen(path,"wb");assert(out);
#define PUT(ptr,nbytes) do{size_t z=(nbytes);assert(fwrite((ptr),1,z,out)==z);}while(0)
    PUT(magic,8); PUT(&f,sizeof f); PUT(tris,f.triangles*sizeof tris[0]); PUT(mats,f.materials*sizeof mats[0]);
    PUT(b->offsets,(f.cols*f.rows+1)*4);PUT(b->refs,f.refs*4);
    PUT(textures,sizeof textures);PUT(light,sizeof light);PUT(xlat,sizeof xlat);
    PUT(gamma_table,sizeof gamma_table);PUT(checker,f.width+f.height);
    PUT(pixels,(size_t)f.pitch*f.height*4);
#undef PUT
    assert(!fclose(out));
}
static uint64_t hash_pixels(const mx_u32 *p,size_t n){
    uint64_t h=14695981039346656037ull;
    for(size_t i=0;i<n;i++){h^=p[i];h*=1099511628211ull;}
    return h;
}
static void equal(const mx_u32 *a,const mx_u32 *b,size_t n,unsigned pitch,const char *label){
    if(!memcmp(a,b,n*4))return;
    for(size_t i=0;i<n;i++)if(a[i]!=b[i]){
        fprintf(stderr,"%s at %zu,%zu: %08x != %08x\n",label,i%pitch,i/pitch,a[i],b[i]);abort();
    }
}
static void scenario(unsigned w,unsigned h,unsigned pitch,bool wide,unsigned count,const char *out) {
    s_render_width=w;s_render_height=h;s_destmap_pitch=(int)pitch;
    s_render_scale=(float)h/384.0f;s_render_x_origin=((float)w-496*s_render_scale)*0.5f;
    s_render_side_pad=0;s_native_rendered=true;s_wide_parsed=wide;n=0;rng=234554;
    crtc_x=wide?-6:3;crtc_y=wide?4:-2;
    for(unsigned x=0;x<w;x++)checker[x]=s_native_checker_x[x]=(uint8_t)((unsigned)(int)
        floorf((x+0.5f-s_render_x_origin)/s_render_scale)&1);
    for(unsigned y=0;y<h;y++)checker[w+y]=s_native_checker_y[y]=(uint8_t)((unsigned)(int)
        floorf((y+0.5f)/s_render_scale)&1);
    /* Front checker, then translucent and opaque overlapping triangles; reversed
     * priority produces a different surface. These also touch tile seams. */
    make(7,35,80,250,200,8);make(8,35,80,250,200,101);make(9,35,80,250,200,0);
    const unsigned ordered_prefix=n;
    for(unsigned i=0;i<count;i++){
        float ax=(float)(rand16()%670)-90.f,ay=(float)(rand16()%420)-18.f;
        float bw=(float)(rand16()%120)+4.f,bh=(float)(rand16()%80)+3.f;
        make(i+100,ax,ay,bw,bh,i);
    }
    const size_t cells=(size_t)pitch*h;
    mx_u32 *base=calloc(cells,4),*tile=calloc(cells,4),*cpu=calloc(cells,4);
    assert(base&&tile&&cpu);
    for(unsigned y=0;y<h;y++)for(unsigned x=w;x<pitch;x++)
        base[y*pitch+x]=tile[y*pitch+x]=cpu[y*pitch+x]=0xA5A5A5A5u;
    MxFrame f={w,h,pitch,(w+15)/16,(h+15)/16,n,n,0};
    MxBins b; assert(mx_bin(&f,tris,&b)); f.refs=b.count;
    s_destmap=base;
    const double t0=clocktime();
    for(unsigned i=0;i<n;i++)legacy_draw(i,0,h);
    const double t1=clocktime();
    s_destmap=tile;
    unsigned largest=0;
    for(unsigned t=0;t<f.cols*f.rows;t++){
        const unsigned x=t%f.cols*16,y=t/f.cols*16, begin=b.offsets[t],end=b.offsets[t+1];
        if(end-begin>largest)largest=end-begin;
        fixture_clip_x_min=(int)x;fixture_clip_x_max=(int)x+16;
        for(unsigned k=begin;k<end;k++) {
            assert(k==begin||b.refs[k-1]<b.refs[k]);
            legacy_draw(b.refs[k],(int)y,(int)y+16);
        }
    }
    fixture_clip_x_min=fixture_clip_x_max=-1;
    equal(base,tile,cells,pitch,"binned unchanged v0.11 replay");
    const double t2=clocktime();
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
        uint32_t broken=0;
        cpu[(size_t)y*pitch+x]=mx_pixel(f,x,y,tris,mats,b.offsets,b.refs,textures,
            light,xlat,gamma_table,checker,&broken);
        assert(!broken);
    }
    equal(base,cpu,cells,pitch,"shared host/native compute parity");
    const double t3=clocktime();
    unsigned visible=0;for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)visible+=!!base[y*pitch+x];
    assert(visible>100);
    /* First-write priority matters: deliberately reverse the front fixtures. */
    for(unsigned y=0;y<h;y++)memset(tile+(size_t)y*pitch,0,4*w);
    for(unsigned i=ordered_prefix;i>0;i--)legacy_draw(i-1,0,h);
    for(unsigned i=ordered_prefix;i<n;i++)legacy_draw(i,0,h);
    assert(memcmp(tile,base,cells*4)!=0);
    if(out)save(out,f,&b,base);
    printf("%ux%u pitch=%u, %u triangles, %u refs max=%u, %u samples; exact %016" PRIx64
      "; legacy %.2f ms, replay %.2f ms, pixel-C %.2f ms\n",w,h,pitch,n,b.count,largest,
      visible,hash_pixels(base,cells),1000*(t1-t0),1000*(t2-t1),1000*(t3-t2));
    mx_bins_free(&b);free(base);free(tile);free(cpu);s_destmap=NULL;
}
int main(int argc,char **argv){
    init_tables();
    scenario(319,177,323,false,46,argc>1?"fixture-edge.bin":NULL);
    scenario(775,341,784,true,216,argc>1?"fixture-odd.bin":NULL);
    scenario(2868,1320,3072,true,1500,argc>1?"fixture-native.bin":NULL);
    MxFrame f={2868,1320,3072,(2868+15)/16,(1320+15)/16,150,1,0};
    for(unsigned i=0;i<150;i++)tris[i]=(MxTriangle){.bounds={0,0,2868,1320},.inv_area=1,.material=0};
    MxBins b; assert(!mx_bin(&f,tris,&b)); assert(!b.offsets&&!b.refs);
    f.triangles=1;tris[0].bounds.minx=-1;assert(!mx_bin(&f,tris,&b));
    (void)argv;
}
