#define _GNU_SOURCE  // memmem.
#include "xmltv.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <zlib.h>

#include "xmlread.h"

#define ELEMENT_MAX (256u << 10)  // A <programme> longer than this is broken: skipped.
#define INFLATE_CHUNK 65536

typedef struct {
    LiveProgram programs[XMLTV_PER_CHANNEL];
    char *descs[XMLTV_PER_CHANNEL];  // Each program's description (malloc'd), or NULL.
} SlotData;

typedef struct {
    const char *id;               // Points into ids given (the caller keeps them).
    SlotData *data;               // Allocated only for a channel with matching programs.
    int count;
} Slot;

typedef struct {
    char name[128], id[128];
    int channel;
    bool ambiguous;
} Alias;

struct XmltvReader {
    Alias *aliases;
    int *fallback;
    int exact;
    bool bound;
    Slot *slots;                  // One per different id, sorted by id.
    int slot_count;
    int *slot_of;                 // Each channel's slot, -1 for none.
    int channel_count;
    int64_t from, until;
    int64_t desc_until;           // Descriptions are kept for programs starting before this (0: none).
    int matched;
    bool started, gzip, inflating, broken;
    z_stream z;
    char *pending;                // Text not read yet (a <programme> cut by a chunk's end).
    size_t pending_length, pending_capacity;
};

static int byId(const void *a, const void *b)
{
    return strcmp(((const Slot *)a)->id, ((const Slot *)b)->id);
}

XmltvReader *xmltvBegin(const char *const *ids, int count, int64_t from_s, int64_t until_s)
{
    XmltvReader *r = calloc(1, sizeof(XmltvReader));
    if (!r)
        return NULL;
    r->from = from_s;
    r->until = until_s;
    r->channel_count = count;
    r->slots = count > 0 ? calloc((size_t)count, sizeof(Slot)) : NULL;
    r->slot_of = count > 0 ? malloc((size_t)count * sizeof(int)) : NULL;
    if (count > 0 && (!r->slots || !r->slot_of)) {
        xmltvFree(r);
        return NULL;
    }
    for (int i = 0; i < count; i++)
        if (ids[i] && ids[i][0])
            r->slots[r->slot_count++].id = ids[i];
    qsort(r->slots, (size_t)r->slot_count, sizeof(Slot), byId);
    int unique = 0;
    for (int i = 0; i < r->slot_count; i++)
        if (unique == 0 || strcmp(r->slots[unique - 1].id, r->slots[i].id))
            r->slots[unique++] = r->slots[i];
    r->slot_count = unique;
    for (int i = 0; i < count; i++) {
        Slot key = {.id = ids[i] ? ids[i] : ""};
        Slot *found = key.id[0] ? bsearch(&key, r->slots, (size_t)r->slot_count, sizeof(Slot), byId) : NULL;
        r->slot_of[i] = found ? (int)(found - r->slots) : -1;
    }
    return r;
}

void xmltvFree(XmltvReader *r)
{
    if (!r)
        return;
    if (r->inflating)
        inflateEnd(&r->z);
    for (int i = 0; i < r->slot_count; i++) {
        if (!r->slots[i].data) continue;
        for (int j = 0; j < XMLTV_PER_CHANNEL; j++)
            free(r->slots[i].data->descs[j]);
        free(r->slots[i].data);
    }
    free(r->aliases);
    free(r->fallback);
    free(r->slots);
    free(r->slot_of);
    free(r->pending);
    free(r);
}


static void stationKey(const char *name,char *out)
{
    const char *colon=strchr(name,':');
    if (colon && colon-name<=5) name=colon+1;
    int n=0;
    for (const unsigned char *p=(const unsigned char*)name; *p && n<127; p++) {
        if (*p==0xe1 && p[1]==0xb4) break; // superscript quality flags
        if (*p==0xe1 && p[1]==0xb5) break;
        if (*p==0xca && p[1]==0xb3) break;
        if (*p=='&' && n<124) {memcpy(out+n,"and",3);n+=3;}
        else if (isalnum(*p) || *p>=128 || *p=='+') out[n++]=tolower(*p);
    }
    out[n]=0;
    const char *suffix[]={"fullhd","1080p","720p","fhd","uhd","hd","sd","4k"};
    for (size_t i=0;i<sizeof(suffix)/sizeof(*suffix);i++) {
        int len=strlen(suffix[i]);
        if (n>len+1 && !strcmp(out+n-len,suffix[i])) {out[n-len]=0;break;}
    }
}

static int byName(const void *a,const void *b)
{
    return strcmp(((const Alias*)a)->name,((const Alias*)b)->name);
}

void xmltvChannelNames(XmltvReader *r,const char *const *names)
{
    if (!r || !names || !r->channel_count || r->started || r->aliases) return;
    r->aliases=calloc(r->channel_count,sizeof(Alias));
    if (!r->aliases) return;
    for (int i=0;i<r->channel_count;i++) {
        r->aliases[i].channel=i;
        stationKey(names[i]?names[i]:"",r->aliases[i].name);
    }
    qsort(r->aliases,r->channel_count,sizeof(Alias),byName);
}

static void addAlias(XmltvReader *r,const char *name,const char *id)
{
    Alias key={0};
    stationKey(name,key.name);
    if (!key.name[0] || !id[0]) return;
    Alias *a=bsearch(&key,r->aliases,r->channel_count,sizeof(Alias),byName);
    if (!a) return;
    while (a>r->aliases && !strcmp(a[-1].name,key.name)) a--;
    for (;a<r->aliases+r->channel_count && !strcmp(a->name,key.name);a++) {
        if (a->id[0] && strcmp(id,a->id)) a->ambiguous=true;
        else snprintf(a->id,sizeof(a->id),"%s",id);
    }
}

static void readStation(XmltvReader *r,const char *text,size_t len)
{
    XmlReader x;
    xmlBegin(&x,text,len);
    if (xmlNext(&x)!=XML_OPEN || strcmp(x.name,"channel")) return;
    char id[128]="",name[128]="";
    xmlAttr(&x,"id",id,sizeof(id));
    bool display=false;
    size_t used=0;
    for (XmlToken t;(t=xmlNext(&x))!=XML_END;) {
        if (t==XML_OPEN && !strcmp(x.name,"display-name")) {display=true;used=0;name[0]=0;}
        else if (display && t==XML_TEXT) used=xmlTextAppend(&x,name,sizeof(name),used);
        else if (display && t==XML_CLOSE) {addAlias(r,name,id);display=false;}
    }
}

static void bindStations(XmltvReader *r)
{
    r->bound=true;
    if (!r->aliases) return;
    int n=r->channel_count;
    // Reuse a sibling feed's unique ID only if XMLTV didn't provide a display match.
    for (int i=0;i<n;) {
        int end=i+1;
        while (end<n && !strcmp(r->aliases[i].name,r->aliases[end].name)) end++;
        const char *id=NULL;
        bool many=false;
        for (int j=i;j<end;j++) {
            int channel=r->aliases[j].channel, k=r->slot_of[channel];
            if (k<0) continue;
            const char *candidate=r->slots[k].id;
            char normalized[128];
            stationKey(candidate,normalized);
            if (!strcmp(normalized,r->aliases[i].name)) continue;
            if (id && strcmp(id,candidate)) many=true;
            id=candidate;
        }
        if (id && !many && *r->aliases[i].name && strlen(id)<128)
            for (int j=i;j<end;j++)
                if (!r->aliases[j].id[0] && !r->aliases[j].ambiguous)
                    snprintf(r->aliases[j].id,128,"%s",id);
        i=end;
    }
    r->fallback=malloc(n*sizeof(int));
    if (!r->fallback) return;
    for (int i=0;i<n;i++) r->fallback[i]=-1;
    Slot *slots=realloc(r->slots,(r->slot_count+n)*sizeof(Slot));
    if (!slots) return;
    r->slots=slots;
    r->exact=r->slot_count;
    for (int i=0;i<n;i++) {
        Alias *a=&r->aliases[i];
        if (!a->ambiguous && a->id[0]) slots[r->slot_count++]=(Slot){.id=a->id};
    }
    qsort(slots+r->exact,r->slot_count-r->exact,sizeof(Slot),byId);
    int end=r->exact;
    for (int i=r->exact;i<r->slot_count;i++)
        if (i==r->exact || strcmp(slots[i].id,slots[end-1].id)) slots[end++]=slots[i];
    r->slot_count=end;
    for (int i=0;i<n;i++) {
        Alias *a=&r->aliases[i];
        if (a->ambiguous || !a->id[0]) continue;
        Slot key={.id=a->id};
        Slot *found=bsearch(&key,slots,r->exact,sizeof(Slot),byId);
        if (!found) found=bsearch(&key,slots+r->exact,end-r->exact,sizeof(Slot),byId);
        if (found) r->fallback[a->channel]=(int)(found-slots);
    }
}
// --- Times ---

static int64_t daysFromCivil(int64_t y, int m, int d)  // Days since 1970-01-01 (Howard Hinnant's).
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static bool digits(const char *p, int n, int *out)
{
    int v = 0;
    for (int i = 0; i < n; i++) {
        if (!isdigit((unsigned char)p[i]))
            return false;
        v = v * 10 + (p[i] - '0');
    }
    *out = v;
    return true;
}

int64_t xmltvParseTime(const char *text)
{
    int y, mo, d, h = 0, mi = 0, s = 0;
    if (!text || !digits(text, 4, &y) || !digits(text + 4, 2, &mo) || !digits(text + 6, 2, &d))
        return 0;
    const char *p = text + 8;
    if (digits(p, 2, &h) && digits(p + 2, 2, &mi)) {
        p += 4;
        if (digits(p, 2, &s))
            p += 2;
    }
    if (y < 1970 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60)
        return 0;
    int64_t t = daysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s;
    while (*p == ' ')
        p++;
    int zh, zm;
    if ((*p == '+' || *p == '-') && digits(p + 1, 2, &zh) && digits(p + 3, 2, &zm)) {
        int64_t zone = zh * 3600 + zm * 60;
        t -= *p == '+' ? zone : -zone;
    }
    return t;
}

// --- Programs ---

// Keeps p (and desc, taken: freed if p isn't kept) for slot, by start: the earliest ones when it's full.
static bool keep(Slot *slot, const LiveProgram *p, char *desc)
{
    if (!slot->data) {
        slot->data = calloc(1, sizeof(*slot->data));
        if (!slot->data) { free(desc); return false; }
    }
    SlotData *data = slot->data;
    for (int i = 0; i < slot->count; i++)
        if (data->programs[i].start == p->start) {
            free(desc);
            return true;  // Said twice (guides merged from several sources).
        }
    int at = slot->count;
    while (at > 0 && data->programs[at - 1].start > p->start)
        at--;
    if (at >= XMLTV_PER_CHANNEL) {
        free(desc);
        return true;
    }
    if (slot->count == XMLTV_PER_CHANNEL) {  // The last one goes.
        free(data->descs[XMLTV_PER_CHANNEL - 1]);
        data->descs[XMLTV_PER_CHANNEL - 1] = NULL;
    }
    int moving = (slot->count < XMLTV_PER_CHANNEL ? slot->count : XMLTV_PER_CHANNEL - 1) - at;
    memmove(&data->programs[at + 1], &data->programs[at], (size_t)moving * sizeof(LiveProgram));
    memmove(&data->descs[at + 1], &data->descs[at], (size_t)moving * sizeof(char *));
    data->programs[at] = *p;
    data->descs[at] = desc;
    if (slot->count < XMLTV_PER_CHANNEL)
        slot->count++;
    return true;
}

// One <programme ...>...</programme> element.
static void readProgramme(XmltvReader *r, const char *text, size_t length)
{
    XmlReader x;
    xmlBegin(&x, text, length);
    if (xmlNext(&x) != XML_OPEN || strcmp(x.name, "programme"))
        return;
    char channel[128], start[48], stop[48];
    xmlAttr(&x, "channel", channel, sizeof(channel));
    xmlAttr(&x, "start", start, sizeof(start));
    xmlAttr(&x, "stop", stop, sizeof(stop));
    Slot key = {.id = channel};
    if (!r->bound) bindStations(r);
    int n=r->aliases && r->exact ? r->exact : r->slot_count;
    Slot *slot = channel[0] && n ? bsearch(&key,r->slots,n,sizeof(Slot),byId) : NULL;
    if (!slot && r->slot_count>n)
        slot=bsearch(&key,r->slots+n,r->slot_count-n,sizeof(Slot),byId);
    if (!slot)
        return;
    LiveProgram p;
    memset(&p, 0, sizeof(p));
    p.start = xmltvParseTime(start);
    p.end = xmltvParseTime(stop);
    if (!p.start || p.end <= p.start || p.end <= r->from || p.start >= r->until)
        return;
    // The first <title> and the first <desc> (when descriptions are kept for it).
    bool want_desc = r->desc_until && p.start < r->desc_until;
    char desc[XMLTV_DESC_MAX] = "";
    enum { NONE, TITLE, DESC } in = NONE;
    size_t title_length = 0, desc_length = 0;
    bool had_title = false, had_desc = false;
    for (XmlToken t; (t = xmlNext(&x)) != XML_END;) {
        if (t == XML_OPEN && in == NONE && !strcmp(x.name, "title") && !had_title)
            in = TITLE;
        else if (t == XML_OPEN && in == NONE && want_desc && !strcmp(x.name, "desc") && !had_desc)
            in = DESC;
        else if (t == XML_CLOSE && in != NONE) {
            had_title |= in == TITLE;
            had_desc |= in == DESC;
            in = NONE;
            if (had_title && (had_desc || !want_desc))
                break;
        } else if (t == XML_TEXT && in == TITLE)
            title_length = xmlTextAppend(&x, p.title, sizeof(p.title), title_length);
        else if (t == XML_TEXT && in == DESC)
            desc_length = xmlTextAppend(&x, desc, sizeof(desc), desc_length);
    }
    r->matched++;
    if (!keep(slot, &p, desc[0] ? strdup(desc) : NULL)) r->broken = true;
}

// Reads the whole <programme> elements in pending, and keeps what may start the next.
static void readPending(XmltvReader *r)
{
    static const char OPEN[] = "<programme", CLOSE[] = "</programme>";
    char *text = r->pending, *end = r->pending + r->pending_length;
    char *at = text;
    for (;;) {
        char *start = memmem(at, (size_t)(end - at), OPEN, sizeof(OPEN) - 1);
        if (r->aliases && !r->bound) {
            char *ch=memmem(at,(size_t)((start?start:end)-at),"<channel",8);
            if (ch) {
                char *close=memmem(ch,(size_t)(end-ch),"</channel>",10);
                if (!close || (start && close>start)) {
                    if (start || end-ch>ELEMENT_MAX) {at=ch+8;continue;}
                    at=ch;
                    break;
                }
                readStation(r,ch,(size_t)(close+10-ch));
                at=close+10;
                continue;
            }
        }
        if (!start) {
            // Nothing begins here: keep only a tail that could be the start of "<programme".
            size_t keep_tail = (size_t)(end - at) < sizeof(OPEN) ? (size_t)(end - at) : sizeof(OPEN) - 1;
            at = end - keep_tail;
            break;
        }
        char *stop = memmem(start, (size_t)(end - start), CLOSE, sizeof(CLOSE) - 1);
        if (!stop) {
            at = start;
            if ((size_t)(end - start) > ELEMENT_MAX)
                at = start + sizeof(OPEN) - 1;  // Broken: past it.
            break;
        }
        stop += sizeof(CLOSE) - 1;
        readProgramme(r, start, (size_t)(stop - start));
        at = stop;
    }
    r->pending_length = (size_t)(end - at);
    memmove(r->pending, at, r->pending_length);
}

static bool addText(XmltvReader *r, const char *data, size_t size)
{
    if (r->pending_length + size > r->pending_capacity) {
        size_t capacity = (r->pending_length + size) * 2;
        char *grown = realloc(r->pending, capacity);
        if (!grown)
            return false;
        r->pending = grown;
        r->pending_capacity = capacity;
    }
    memcpy(r->pending + r->pending_length, data, size);
    r->pending_length += size;
    readPending(r);
    return !r->broken;
}

bool xmltvFeed(XmltvReader *r, const void *data, size_t size)
{
    if (r->broken)
        return false;
    const unsigned char *bytes = data;
    if (!r->started && size > 0) {
        r->started = true;
        r->gzip = size >= 2 && bytes[0] == 0x1F && bytes[1] == 0x8B;
        if (r->gzip) {
            memset(&r->z, 0, sizeof(r->z));
            if (inflateInit2(&r->z, 16 + MAX_WBITS) != Z_OK) {
                r->broken = true;
                return false;
            }
            r->inflating = true;
        }
    }
    if (!r->gzip) {
        if (!addText(r, data, size))
            r->broken = true;
        return !r->broken;
    }
    r->z.next_in = (Bytef *)bytes;
    r->z.avail_in = (uInt)size;
    char out[INFLATE_CHUNK];
    while (r->z.avail_in > 0) {
        r->z.next_out = (Bytef *)out;
        r->z.avail_out = sizeof(out);
        int rc = inflate(&r->z, Z_NO_FLUSH);
        if (rc != Z_OK && rc != Z_STREAM_END && rc != Z_BUF_ERROR) {
            r->broken = true;
            return false;
        }
        size_t made = sizeof(out) - r->z.avail_out;
        if (made && !addText(r, out, made)) {
            r->broken = true;
            return false;
        }
        if (rc == Z_STREAM_END) {
            // Another gzip member may follow (some guides are several glued together).
            if (r->z.avail_in > 0 && inflateReset(&r->z) != Z_OK) {
                r->broken = true;
                return false;
            }
            if (r->z.avail_in == 0)
                break;
        } else if (rc == Z_BUF_ERROR && made == 0) {
            break;
        }
    }
    return true;
}

const LiveProgram *xmltvPrograms(const XmltvReader *r, int channel, int *count)
{
    int slot = channel >= 0 && channel < r->channel_count ? r->slot_of[channel] : -1;
    if (r->fallback && channel>=0 && channel<r->channel_count && (slot<0 || !r->slots[slot].count))
        slot=r->fallback[channel];
    *count = slot >= 0 ? r->slots[slot].count : 0;
    return slot >= 0 && r->slots[slot].data ? r->slots[slot].data->programs : NULL;
}

void xmltvKeepDescriptions(XmltvReader *r, int64_t until_s)
{
    r->desc_until = until_s;
}

const char *xmltvDescription(const XmltvReader *r, int channel, int index)
{
    int slot = channel >= 0 && channel < r->channel_count ? r->slot_of[channel] : -1;
    if (r->fallback && channel>=0 && channel<r->channel_count && (slot<0 || !r->slots[slot].count))
        slot=r->fallback[channel];
    return slot >= 0 && index >= 0 && index < r->slots[slot].count ? r->slots[slot].data->descs[index] : NULL;
}

int xmltvMatched(const XmltvReader *r)
{
    return r->matched;
}

int xmltvCoverage(const XmltvReader *r, int *recovered)
{
    int total=0;
    *recovered=0;
    if (!r) return 0;
    for (int i=0;i<r->channel_count;i++) {
        int count=0;
        xmltvPrograms(r,i,&count);
        if (!count) continue;
        total++;
        if (r->slot_of[i]<0 || !r->slots[r->slot_of[i]].count) (*recovered)++;
    }
    return total;
}
