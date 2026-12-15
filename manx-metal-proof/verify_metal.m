#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <mach/mach_time.h>
#include <string.h>
#include "manx_tile_types.h"

struct Slice { const void *p; NSUInteger bytes; };
static BOOL split(NSData *data, MxFrame *f, struct Slice s[11], struct Slice *gold) {
    if (data.length<8+sizeof *f || memcmp(data.bytes,"MXTILE1\0",8)) return NO;
    const uint8_t *p=data.bytes; memcpy(f,p+8,sizeof *f);
    if (!f->width || f->width>MX_FRAME_MAX_W || !f->height || f->height>MX_FRAME_MAX_H ||
        f->pitch<f->width || f->pitch>MX_FRAME_MAX_W ||
        f->cols!=(f->width+15)/16 || f->rows!=(f->height+15)/16 ||
        f->refs>MX_MAX_REFS || f->triangles>MX_MAX_TRIS || f->materials>MX_MAX_TRIS)
        return NO;
    const NSUInteger lengths[10] = {f->triangles*sizeof(MxTriangle), f->materials*sizeof(MxMaterial),
        (f->cols*f->rows+1)*4, f->refs*4, 2*MX_TEX_WORDS*4, MX_LUMA_BYTES,
        2*MX_XLAT_WORDS, MX_GAMMA_BYTES, f->width+f->height, (NSUInteger)f->pitch*f->height*4};
    s[0]=(struct Slice){p+8,sizeof *f};
    NSUInteger next=8+sizeof *f;
    for (unsigned i=0;i<10;i++) {
        if (lengths[i]>data.length-next) return NO;
        s[i+1]=(struct Slice){p+next,lengths[i]};
        next+=lengths[i];
    }
    *gold=s[10];
    return next==data.length;
}
static double ms(uint64_t a,uint64_t b) {
    static mach_timebase_info_data_t info;
    if (!info.denom) mach_timebase_info(&info);
    return (double)(b-a)*info.numer/info.denom/1e6;
}
static BOOL test(id<MTLDevice> device,id<MTLComputePipelineState> p,NSString *path) {
    NSData *bytes=[NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:NULL];
    MxFrame frame; struct Slice inputs[11],gold;
    if (!split(bytes,&frame,inputs,&gold)) {
        fprintf(stderr,"Malformed fixture: %s\n",path.UTF8String);return NO;
    }
    id<MTLCommandQueue> queue=[device newCommandQueue];
    NSMutableArray<id<MTLBuffer>> *buffers=[NSMutableArray arrayWithCapacity:12];
    for (unsigned i=0;i<10;i++){
        id<MTLBuffer> b=[device newBufferWithLength:MAX(inputs[i].bytes,4u) options:MTLResourceStorageModeShared];
        if (!b)return NO;
        [buffers addObject:b];
    }
    id<MTLBuffer> surface=[device newBufferWithLength:gold.bytes options:MTLResourceStorageModeShared];
    id<MTLBuffer> fault=[device newBufferWithLength:4 options:MTLResourceStorageModeShared];
    if (!queue||!surface||!fault||p.maxTotalThreadsPerThreadgroup<256)return NO;
    [buffers addObject:surface];[buffers addObject:fault];
    for (unsigned round=0;round<7;round++) @autoreleasepool {
        memset(surface.contents,0xa5,gold.bytes);*(uint32_t *)fault.contents=0;
        const uint64_t copy0=mach_continuous_time();
        for (unsigned i=0;i<10;i++)memcpy(buffers[i].contents,inputs[i].p,inputs[i].bytes);
        const uint64_t copy1=mach_continuous_time();
        id<MTLCommandBuffer> c=[queue commandBuffer];
        id<MTLComputeCommandEncoder> e=[c computeCommandEncoder];
        if (!c||!e)return NO;
        [e setComputePipelineState:p];
        for (unsigned i=0;i<12;i++)[e setBuffer:buffers[i] offset:0 atIndex:i];
        [e dispatchThreadgroups:MTLSizeMake(frame.cols,frame.rows,1) threadsPerThreadgroup:MTLSizeMake(16,16,1)];
        [e endEncoding];[c commit];[c waitUntilCompleted];
        const uint64_t end=mach_continuous_time();
        if (c.status!=MTLCommandBufferStatusCompleted) {
            fprintf(stderr,"Metal dispatch failed: %s\n",c.error.localizedDescription.UTF8String);return NO;
        }
        if (*(const uint32_t *)fault.contents) {
            fprintf(stderr,"Invalid native shader access: %s\n",path.UTF8String);return NO;
        }
        if (memcmp(surface.contents,gold.p,gold.bytes)) {
            const uint32_t *a=surface.contents;
            const uint8_t *b=gold.p;
            size_t first=0,num=0;uint32_t expected=0;
            for (size_t k=0;k<gold.bytes/4;k++){
                uint32_t v;memcpy(&v,b+4*k,4);
                if(a[k]!=v){if(!num){first=k;expected=v;}++num;}
            }
            fprintf(stderr,"%s: %zu mismatching pixels incl pitch, first x=%zu y=%zu Metal=%08x C=%08x\n",
                path.UTF8String,num,first%frame.pitch,first/frame.pitch,a[first],expected);return NO;
        }
        const double gpu=c.GPUEndTime>c.GPUStartTime ? (c.GPUEndTime-c.GPUStartTime)*1000.0 : -1.0;
        printf("%s %ux%u pass=%u exact: fixture snapshot copy %.3fms, encode+wait %.3fms, GPU %.3fms\n",
            path.lastPathComponent.UTF8String,frame.width,frame.height,round,
            ms(copy0,copy1),ms(copy1,end),gpu);
    }
    return YES;
}
int main(int argc,const char **argv) {
    @autoreleasepool {
        if (argc<3) {
            fprintf(stderr,"Usage: verify_metal <compiled metallib> <fixture.bin> [...]\n");return 64;
        }
        id<MTLDevice> device=MTLCreateSystemDefaultDevice();
        if (!device){fprintf(stderr,"No Metal GPU available\n");return 69;}
        NSError *error=nil;
        NSURL *url=[NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
        id<MTLLibrary> lib=[device newLibraryWithURL:url error:&error];
        id<MTLFunction> fn=[lib newFunctionWithName:@"manx_tile"];
        id<MTLComputePipelineState> p=fn?[device newComputePipelineStateWithFunction:fn error:&error]:nil;
        if (!p){fprintf(stderr,"Metal compile/load failed: %s\n",error.localizedDescription.UTF8String ?: "no kernel");return 65;}
        printf("Device: %s\n",device.name.UTF8String);
        for (int i=2;i<argc;i++)if(!test(device,p,[NSString stringWithUTF8String:argv[i]]))return 1;
    }
    return 0;
}
