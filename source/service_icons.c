#include "service_icons.h"
#include <ctype.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "image_config.h"
#include "stb_image.h"
#include "thumbgen.h"

typedef struct {
    const char *name;
    const unsigned char *jpeg;
    size_t size;
    uint32_t *square, *card;
} Icon;
#include "service_icons.inc"

static Icon *lookup(const char *name)
{
    if (!name) return NULL;
    for (size_t i=0; i<sizeof(icons)/sizeof(*icons); ++i)
        if (!strcasecmp(name, icons[i].name)) return &icons[i];
    return NULL;
}

const uint32_t *serviceIcon(const char *name)
{
    Icon *icon = lookup(name);
    if (!icon) return NULL;
    if (!icon->square) {
        int w,h,c;
        uint32_t *pixels = (uint32_t *)stbi_load_from_memory(icon->jpeg, (int)icon->size, &w,&h,&c,4);
        if (!pixels || w!=256 || h!=256) { stbi_image_free(pixels); return NULL; }
        icon->square = pixels;
    }
    return icon->square;
}

// Strip only provider region prefixes and resolution suffixes. Keep channel
// numbers and sub-brands intact so ESPN 2 never becomes ESPN.
const uint32_t *channelCard(const char *name)
{
    if (!name) return NULL;
    char buf[160];
    const char *p=name;
    if (*p=='[' && strchr(p,']')) p=strchr(p,']')+1;
    p+=strspn(p," |:-");
    size_t n=strcspn(p,"|:");
    if (n<=4 && p[n]) {p+=n+1; p+=strspn(p," |:-");}
    n=strlen(p);
    if (n>=sizeof(buf)) return NULL;
    memcpy(buf,p,n+1);
    while (n) {
        while (n && strchr(" |:-[]()",buf[n-1])) buf[--n]=0;
        size_t end=n;
        while (end && isalnum((unsigned char)buf[end-1])) end--;
        const char *q=buf+end;
        if (!end || (strcasecmp(q,"HD") && strcasecmp(q,"FHD") && strcasecmp(q,"UHD") &&
            strcasecmp(q,"4K") && strcasecmp(q,"SD") && strcasecmp(q,"1080p") && strcasecmp(q,"720p"))) break;
        n=end;
    }
    Icon *icon=lookup(buf);
    if (!icon) return NULL;
    if (icon->card) return icon->card;
    const uint32_t *src=serviceIcon(buf);
    if (!src) return NULL;
    uint32_t *card=malloc(THUMB_W*THUMB_H*sizeof(*card));
    if (!card) return NULL;
    // A square mark centered on a soft backdrop sampled from its own colors.
    unsigned r=0,g=0,b=0;
    for (int i=0;i<256*256;i+=257) {
        r+=src[i]&255; g+=(src[i]>>8)&255; b+=(src[i]>>16)&255;
    }
    const int side=178;
    for (int y=0;y<THUMB_H;y++) for (int x=0;x<THUMB_W;x++) {
        int u=x-(THUMB_W-side)/2, v=y-(THUMB_H-side)/2;
        int dx=u<30?30-u:u>=side-30?u-side+31:0;
        int dy=v<30?30-v:v>=side-30?v-side+31:0;
        int d=512+3*y;
        uint32_t pixel=0xff000000u | (10+r/d) | ((18+g/d)<<8) | ((27+b/d)<<16);
        if (u>=0 && u<side && v>=0 && v<side && dx*dx+dy*dy<=900)
            pixel=src[(v*256/side)*256+u*256/side];
        card[y*THUMB_W+x]=pixel;
    }
    icon->card=card;
    stbi_image_free(icon->square);
    icon->square=NULL;
    return card;
}
