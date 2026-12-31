#include "xtreamvod.h"

#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <jansson.h>

#define POSTER_MAX (IPTV_URL_MAX + 8)

// --- JSON ---

static long long jsonNumber(const json_t *object, const char *key)
{
    const json_t *v = json_object_get(object, key);
    if (json_is_integer(v))
        return (long long)json_integer_value(v);
    if (json_is_real(v))
        return (long long)json_real_value(v);
    if (json_is_string(v))
        return atoll(json_string_value(v));
    return 0;
}

// A string member trimmed, as a copy; NULL if it's missing or empty.
static char *jsonText(const json_t *object, const char *key, size_t max)
{
    const json_t *v = json_object_get(object, key);
    if (!json_is_string(v))
        return NULL;
    const char *s = json_string_value(v);
    size_t length = strlen(s);
    while (length > 0 && isspace((unsigned char)*s)) {
        s++;
        length--;
    }
    while (length > 0 && isspace((unsigned char)s[length - 1]))
        length--;
    if (length == 0)
        return NULL;
    if (length > max)
        length = max;
    char *out = malloc(length + 1);
    if (out) {
        memcpy(out, s, length);
        out[length] = '\0';
    }
    return out;
}

// A picture's address: only http(s), else NULL.
static char *jsonPicture(const json_t *object, const char *key)
{
    char *url = jsonText(object, key, IPTV_URL_MAX - 1);
    if (url && strncasecmp(url, "http://", 7) && strncasecmp(url, "https://", 8)) {
        free(url);
        url = NULL;
    }
    return url;
}

// backdrop_path: a list of addresses (or one), the first http(s) one; else NULL.
static char *jsonBackdrop(const json_t *object)
{
    const json_t *v = json_object_get(object, "backdrop_path");
    if (json_is_string(v))
        return jsonPicture(object, "backdrop_path");
    for (size_t i = 0; json_is_array(v) && i < json_array_size(v); i++) {
        json_t *holder = json_pack("{sO}", "u", json_array_get(v, i));
        char *url = holder ? jsonPicture(holder, "u") : NULL;
        json_decref(holder);
        if (url)
            return url;
    }
    return NULL;
}

// A year from a date ("2024-03-01"), 0 if it doesn't start with one.
static int jsonYear(const json_t *object, const char *key)
{
    const json_t *v = json_object_get(object, key);
    if (json_is_integer(v) && json_integer_value(v) >= 1880 && json_integer_value(v) <= 2100) return (int)json_integer_value(v);
    const char *s = json_is_string(v) ? json_string_value(v) : "";
    int year = 0, digits = 0;
    while (digits < 4 && s[digits] >= '0' && s[digits] <= '9')
        year = year * 10 + (s[digits++] - '0');
    return digits == 4 && year >= 1880 && year <= 2100 ? year : 0;
}

// An extension: letters and digits only, else "mp4".
static void jsonExtension(const json_t *object, const char *key, char out[8])
{
    char *raw = jsonText(object, key, 32);
    const char *ext = raw && raw[0] == '.' ? raw + 1 : raw;
    bool ok = ext && *ext && strlen(ext) < 8;
    for (const char *p = ext; ok && *p; p++)
        ok = isalnum((unsigned char)*p);
    snprintf(out, 8, "%s", ok ? ext : "mp4");
    free(raw);
}

// "Title (2019)": the year out of the name.
static int takeYear(char *name)
{
    size_t n = strlen(name);
    if (n < 7 || name[n - 1] != ')' || name[n - 6] != '(')
        return 0;
    for (size_t i = n - 5; i < n - 1; i++)
        if (!isdigit((unsigned char)name[i]))
            return 0;
    int year = atoi(name + n - 5);
    if (year < 1880 || year > 2100)
        return 0;
    size_t end = n - 6;
    while (end > 0 && name[end - 1] == ' ')
        end--;
    if (end == 0)
        return 0;  // Nothing but the year: kept as the name.
    name[end] = '\0';
    return year;
}

// --- The catalog ---

static void freeFilms(XtreamCatalog *c)
{
    for (int i = 0; i < c->film_count; i++) {
        free(c->films[i].name);
        free(c->films[i].poster);
        xtreamFilmInfoFree(&c->films[i].info);
    }
    free(c->films);
    c->films = NULL;
    c->film_count = 0;
}

void xtreamEpisodesFree(XtreamEpisode *episodes, int count)
{
    for (int i = 0; i < count; i++) {
        free(episodes[i].title);
        free(episodes[i].plot);
        free(episodes[i].still);
    }
    free(episodes);
}

static void freeShows(XtreamCatalog *c)
{
    for (int i = 0; i < c->show_count; i++) {
        XtreamShow *s = &c->shows[i];
        free(s->name);
        free(s->cover);
        free(s->plot);
        free(s->genre);
        free(s->backdrop);
        xtreamEpisodesFree(s->episodes, s->episode_count);
    }
    free(c->shows);
    c->shows = NULL;
    c->show_count = 0;
}

void xtreamCatalogFree(XtreamCatalog *c)
{
    freeFilms(c);
    freeShows(c);
    free(c->film_groups);
    free(c->show_groups);
    c->film_groups = c->show_groups = NULL;
    c->film_group_count = c->show_group_count = 0;
}

// --- Categories ---

// A string or a whole number, as text ("" if neither).
static void jsonIdOf(const json_t *v, char *out, size_t size)
{
    if (json_is_string(v))
        snprintf(out, size, "%s", json_string_value(v));
    else if (json_is_integer(v))
        snprintf(out, size, "%lld", (long long)json_integer_value(v));
    else
        out[0] = '\0';
}

static void jsonId(const json_t *object, const char *key, char *out, size_t size)
{
    jsonIdOf(json_object_get(object, key), out, size);
}

// Preserve every provider ID until the catalog has been matched. Only the
// display names are normalized here, then adjacent buckets are combined.
static const char *serviceName(const char *name)
{
    static const struct { const char *key, *label; } brands[] = {
        {"amazon","Prime Video"},{"amzn","Prime Video"},{"appletvplus","Apple TV+"},{"netflx","Netflix"},{"disney","Disney+"}, {"apple+","Apple TV+"}, {"discovery+","Discovery+"},
        {"dreamworks","DreamWorks"}, {"discoveryplus","Discovery+"}, {"netflix", "Netflix"}, {"netfl1x", "Netflix"}, {"netfilx", "Netflix"}, {"primevideo", "Prime Video"}, {"amazonprime", "Prime Video"},
        {"disneyplus", "Disney+"}, {"disney+", "Disney+"}, {"hbomax", "HBO Max"},
        {"appletv", "Apple TV+"}, {"paramount+", "Paramount+"}, {"paramountplus", "Paramount+"},
        {"tubi","Tubi"}, {"plutotv","Pluto TV"}, {"starz","Starz"}, {"peacock", "Peacock"}, {"hulu", "Hulu"}, {"crunchyroll", "Crunchyroll"}
    };
    char key[IPTV_GROUP_MAX];
    size_t n = 0;
    for (const unsigned char *s = (const unsigned char *)name; *s && n + 1 < sizeof(key); s++)
        if (isalnum(*s) || *s == '+') key[n++] = (char)tolower(*s);
    key[n] = 0;
    for (size_t i = 0; i < sizeof(brands)/sizeof(brands[0]); i++)
        if (strstr(key, brands[i].key)) return brands[i].label;
    if (!strncmp(key,"hbo",3)) return "HBO Max";
    if (!strcmp(key, "hbo") || !strcmp(key, "max")) return "HBO Max";
    if (!strcmp(key, "disney")) return "Disney+";
    if (!strcmp(key, "amazon")) return "Prime Video";
    if (!strcmp(key,"prime")) return "Prime Video";
    return NULL;
}

static bool hasTag(const char *text,const char *key)
{
    for (; text && *text; text++)
        if (!strncasecmp(text,key,strlen(key))) return true;
    return false;
}

static void readTags(IptvGroup *g, const char *s)
{
    g->mature |= hasTag(s,"adult") || hasTag(s,"18+") || hasTag(s,"+18") ||
                 hasTag(s,"xxx") || hasTag(s,"porn") || hasTag(s,"erotic");
    g->uhd |= hasTag(s,"4k") || hasTag(s,"uhd") || hasTag(s,"3840") || hasTag(s,"⁴ᴷ");
    g->hdr |= hasTag(s,"hdr") || hasTag(s,"dolby vis");
    if (!strncasecmp(s,"English ",8)) strcpy(g->language,"EN");
    if (strlen(s)>3 && isalpha((unsigned char)s[0]) && isalpha((unsigned char)s[1]) &&
        (s[2]=='|' || s[2]==':' || !strncmp(s+2," - ",3))) {
        g->language[0]=toupper((unsigned char)s[0]);
        g->language[1]=toupper((unsigned char)s[1]);
    }
}

static void cleanLabel(char *s, bool title)
{
    const char *prefix[]={"4K-A+ - ","4K-NF - ","4K-AMZ - ","4K - ","A+ - ","NF - ","EN - ","US | ","EN | ","UK | "};
    for (unsigned i=0;i<sizeof(prefix)/sizeof(*prefix);i++) {
        size_t n=strlen(prefix[i]);
        if (!strncasecmp(s,prefix[i],n) && s[n]) memmove(s,s+n,strlen(s+n)+1);
    }
    if (!title && !strncasecmp(s,"English ",8) && s[8]) memmove(s,s+8,strlen(s+8)+1);
    if (title) {
        size_t n=strlen(s);
        if (n>12 && s[n-6]==')' && s[n-5]==' ' && s[n-4]=='(' && s[n-1]==')' &&
            isupper((unsigned char)s[n-3]) && isupper((unsigned char)s[n-2])) s[n-5]=0;
    } else {
        const char *tags[]={" 4K"," 3840"," UHD"," HDR"," ⁴ᴷ"," Dolby Vision"," ᴴᴰ"," ⁴ᵏ"," ³⁸⁴⁰"," FHD"," HD"," Dolby Audio"," 1080p"," 2160p"," ᵁᴴᴰ"};
        for (size_t i=0;i<sizeof(tags)/sizeof(*tags);i++)
            for (char *p=s+1; *s && *p; p++)
                if (!strncasecmp(p,tags[i],strlen(tags[i]))) { *p=0; break; }
        size_t end=strlen(s);
        while(end>1 && strchr(" -|/",s[end-1])) s[--end]=0;
        if (!strpbrk(s,"abcdefghijklmnopqrstuvwxyz"))
            for (char *p=s+1;*s && *p;p++)
                if (isalpha((unsigned char)p[-1])) *p=tolower((unsigned char)*p);
    }
}

static int ratingOf(const json_t *item)
{
    const json_t *v=json_object_get(item,"rating");
    double r=json_is_string(v)?atof(json_string_value(v)):json_number_value(v);
    if (!(r>0 && r<=10)) r=2*jsonNumber(item,"rating_5based");
    return r>0 && r<=10 ? (int)(r*10+0.5) : 0;
}

static int compareCategory(const void *a, const void *b)
{
    const IptvGroup *x = a, *y = b;
    bool sx = serviceName(x->name) != NULL, sy = serviceName(y->name) != NULL;
    if (sx != sy) return sx ? -1 : 1;
    int order = strcasecmp(x->name, y->name);
    return order ? order : strcmp(x->id, y->id);
}

bool xtreamParseVodCategories(const char *json, XtreamCatalog *c, bool shows)
{
    json_t *root = json ? json_loads(json, 0, NULL) : NULL;
    if (!json_is_array(root)) {
        json_decref(root);
        return false;
    }
    IptvGroup **groups = shows ? &c->show_groups : &c->film_groups;
    int *count = shows ? &c->show_group_count : &c->film_group_count;
    free(*groups);
    *count = 0;
    size_t total = json_array_size(root) < IPTV_GROUPS_MAX ? json_array_size(root) : IPTV_GROUPS_MAX;
    bool *limited = shows ? &c->show_group_limit_reached : &c->film_group_limit_reached;
    *limited = false;
    *groups = total ? calloc(total, sizeof(IptvGroup)) : NULL;
    if (total && !*groups) { json_decref(root); return false; }
    size_t i = 0;
    for (; *groups && i < json_array_size(root) && *count < (int)total; i++) {
        const json_t *item = json_array_get(root, i);
        IptvGroup *g = &(*groups)[*count];
        jsonId(item, "category_id", g->id, sizeof(g->id));
        char *name = jsonText(item, "category_name", IPTV_GROUP_MAX - 1);
        if (g->id[0] && name) {
            readTags(g,name);
            if(hasTag(name,"docu")) strcpy(g->type,"Documentary");
            else if(hasTag(name,"kids")) strcpy(g->type,"Kids");
            else if(hasTag(name,"reality")) strcpy(g->type,"Reality");
            else if(hasTag(name,"drama")) strcpy(g->type,"Drama");
            else if(hasTag(name,"comedy")) strcpy(g->type,"Comedy");
            const char *brand = serviceName(name);
            if (!brand) {
                cleanLabel(name,false);
                if(!strcasecmp(name,"English Kids") || !strcasecmp(name,"Children")) strcpy(name,"Kids");
                if(!strcasecmp(name,"Sci-fi")) brand="Science Fiction";
                if(!strcasecmp(name,"Docu") || !strcasecmp(name,"Documentary")) brand="Documentaries";
            }
            snprintf(g->name, sizeof(g->name), "%s", brand ? brand : name);
            g->count = 0;
            (*count)++;
        } else {
            memset(g, 0, sizeof(*g));
        }
        free(name);
    }
    if (*count > 1)
        qsort(*groups, *count, sizeof(**groups), compareCategory);
    *limited = *count == IPTV_GROUPS_MAX && i < json_array_size(root);
    json_decref(root);
    return true;
}

// The category an item names (category_id, or the first of category_ids), counted: -1 if none of groups.
static int groupOf(const json_t *item, IptvGroup *groups, int count)
{
    char id[IPTV_ID_MAX];
    jsonId(item, "category_id", id, sizeof(id));
    if (!id[0])
        jsonIdOf(json_array_get(json_object_get(item, "category_ids"), 0), id, sizeof(id));
    for (int g = 0; id[0] && g < count; g++)
        if (!strcmp(groups[g].id, id)) {
            groups[g].count++;
            return g;
        }
    return -1;
}

// Drops the categories nothing is in, so that every one offered shows something. moved: each old
// index's new one.
static void dropEmptyGroups(IptvGroup *groups, int *count, int moved[IPTV_GROUPS_MAX])
{
    int kept = 0;
    for (int g = 0; g < *count; g++) {
        moved[g] = -1;
        if (!groups[g].count) continue;
        if (kept && !strcasecmp(groups[g].name, groups[kept-1].name)) {
            groups[kept-1].count += groups[g].count;
            moved[g] = kept - 1;
        } else {
            moved[g] = kept;
            groups[kept++] = groups[g];
        }
    }
    *count = kept;
}

// The relay refreshes these public US charts. The bundled lists support an older relay.
static json_t *chartFor(const json_t *root,bool series)
{
    static const char movies[] =
#include "chart0.inc"
    ;
    static const char tv[] =
#include "chart1.inc"
    ;
    json_t *chart=json_object_get(json_array_get(root,0),"ounce_us_chart");
    if(json_is_array(chart) && json_array_size(chart)>0 && json_array_size(chart)<=100)
        return json_incref(chart);
    return json_loads(series?tv:movies,0,NULL);
}

static int chartRank(json_t *chart,const char *name,int year,bool series)
{
    char key[IPTV_NAME_MAX];
    size_t n=0;
    for(const unsigned char *s=(const unsigned char *)name;*s && n+1<sizeof(key);s++)
        if(*s<128 && isalnum(*s)) key[n++]=tolower(*s);
    key[n]=0;
    if(n<2 || (!series && !year)) return 0;
    size_t i;
    json_t *row;
    json_array_foreach(chart,i,row) {
        const char *title=json_string_value(json_array_get(row,0));
        if(!title || strcmp(title,key)) continue;
        if(!series && json_integer_value(json_array_get(row,1))!=year) continue;
        json_int_t rank=json_integer_value(json_array_get(row,2));
        if(rank>0 && rank<=100) return (int)rank;
    }
    return 0;
}

bool xtreamParseFilms(const char *json, XtreamCatalog *c)
{
    json_t *root = json ? json_loads(json, 0, NULL) : NULL;
    if (!json_is_array(root)) {
        json_decref(root);
        return false;
    }
    freeFilms(c);
    for (int g = 0; g < c->film_group_count; g++)
        c->film_groups[g].count = 0;
    size_t total = json_array_size(root);
    total = total < XTREAM_FILMS_MAX ? total : XTREAM_FILMS_MAX;
    c->films = total ? calloc(total, sizeof(XtreamFilm)) : NULL;
    c->film_limit_reached = false;
    if (total && !c->films) { json_decref(root); return false; }
    size_t i = 0;
    json_t *chart=chartFor(root,false);
    for (; c->films && i < json_array_size(root) && c->film_count < (int)total; i++) {
        const json_t *item = json_array_get(root, i);
        long long id = jsonNumber(item, "stream_id");
        char *name = jsonText(item, "name", IPTV_NAME_MAX - 1);
        if (id <= 0 || !name) {
            free(name);
            continue;
        }
        XtreamFilm *f = &c->films[c->film_count++];
        f->id = id;
        f->group = groupOf(item, c->film_groups, c->film_group_count);
        IptvGroup tags={0};
        if (f->group>=0) tags=c->film_groups[f->group];
        readTags(&tags,name);
        f->uhd=tags.uhd;
        f->hdr=tags.hdr;
        f->mature=tags.mature || jsonNumber(item,"is_adult") || json_is_true(json_object_get(item,"adult"));
        memcpy(f->language,tags.language,3);
        f->rating=ratingOf(item);

        cleanLabel(name,true);
        f->name = name;
        int suffix = takeYear(name);
        f->year = jsonYear(item, "releaseDate");
        if (!f->year) f->year = jsonYear(item, "release_date");
        if (!f->year) f->year = jsonYear(item, "year");
        if (!f->year) f->year = suffix;
        jsonExtension(item, "container_extension", f->ext);
        f->info.genre=jsonText(item,"genre",200);
        if(!f->info.genre && tags.type[0]) f->info.genre=strdup(tags.type);
        f->info.plot=jsonText(item,"plot",1200);
        f->info.backdrop=jsonBackdrop(item);
        f->poster = jsonPicture(item, "stream_icon");
        f->popularity=chartRank(chart,name,f->year,false);
        f->added = jsonNumber(item, "added");

    }
    json_decref(chart);
    c->film_limit_reached = c->film_count == XTREAM_FILMS_MAX && i < json_array_size(root);
    json_decref(root);
    int moved[IPTV_GROUPS_MAX];
    dropEmptyGroups(c->film_groups, &c->film_group_count, moved);
    for (int i = 0; i < c->film_count; i++)
        c->films[i].group = c->films[i].group >= 0 ? moved[c->films[i].group] : -1;
    return true;
}

bool xtreamParseShows(const char *json, XtreamCatalog *c)
{
    json_t *root = json ? json_loads(json, 0, NULL) : NULL;
    if (!json_is_array(root)) {
        json_decref(root);
        return false;
    }
    freeShows(c);
    for (int g = 0; g < c->show_group_count; g++)
        c->show_groups[g].count = 0;
    size_t total = json_array_size(root);
    total = total < XTREAM_SHOWS_MAX ? total : XTREAM_SHOWS_MAX;
    c->shows = total ? calloc(total, sizeof(XtreamShow)) : NULL;
    c->show_limit_reached = false;
    if (total && !c->shows) { json_decref(root); return false; }
    size_t i = 0;
    json_t *chart=chartFor(root,true);
    for (; c->shows && i < json_array_size(root) && c->show_count < (int)total; i++) {
        const json_t *item = json_array_get(root, i);
        long long id = jsonNumber(item, "series_id");
        char *name = jsonText(item, "name", IPTV_NAME_MAX - 1);
        if (id <= 0 || !name) {
            free(name);
            continue;
        }
        XtreamShow *s = &c->shows[c->show_count++];
        s->id = id;
        s->group = groupOf(item, c->show_groups, c->show_group_count);
        IptvGroup tags={0};
        if (s->group>=0) tags=c->show_groups[s->group];
        readTags(&tags,name);
        s->uhd=tags.uhd;
        s->hdr=tags.hdr;
        s->mature=tags.mature || jsonNumber(item,"is_adult") || json_is_true(json_object_get(item,"adult"));
        memcpy(s->language,tags.language,3);
        s->rating=ratingOf(item);

        cleanLabel(name,true);
        s->name = name;
        s->cover = jsonPicture(item, "cover");
        s->plot = jsonText(item, "plot", 2000);
        s->genre = jsonText(item, "genre", 200);
        if(!s->genre && tags.type[0]) s->genre=strdup(tags.type);
        s->backdrop = jsonBackdrop(item);
        s->year = jsonYear(item, "releaseDate");
        if (!s->year)
            s->year = jsonYear(item, "release_date");
        if (!s->year) s->year = jsonYear(item, "first_air_date");
        if (!s->year) s->year = jsonYear(item, "year");
        int suffix=takeYear(name);
        if (!s->year) s->year = suffix;
        s->popularity=chartRank(chart,name,s->year,true);
        s->added = jsonNumber(item, "last_modified");

    }
    json_decref(chart);
    c->show_limit_reached = c->show_count == XTREAM_SHOWS_MAX && i < json_array_size(root);
    json_decref(root);
    int moved[IPTV_GROUPS_MAX];
    dropEmptyGroups(c->show_groups, &c->show_group_count, moved);
    for (int i = 0; i < c->show_count; i++)
        c->shows[i].group = c->shows[i].group >= 0 ? moved[c->shows[i].group] : -1;
    return true;
}

static int byEpisode(const void *a, const void *b)
{
    const XtreamEpisode *x = a, *y = b;
    if (x->season != y->season)
        return x->season < y->season ? -1 : 1;
    return x->episode < y->episode ? -1 : x->episode > y->episode;
}

static void addEpisodes(const json_t *list, int season_key, XtreamEpisode *out, int *count)
{
    for (size_t i = 0; json_is_array(list) && i < json_array_size(list) && *count < XTREAM_EPISODES_MAX; i++) {
        const json_t *item = json_array_get(list, i);
        long long id = jsonNumber(item, "id");
        if (id <= 0)
            continue;
        XtreamEpisode *e = &out[(*count)++];
        e->id = id;
        long long season = jsonNumber(item, "season");
        e->season = season > 0 && season < 1000 ? (int)season : season_key > 0 ? season_key : 1;
        long long number = jsonNumber(item, "episode_num");
        e->episode = number > 0 && number < 100000 ? (int)number : (int)i + 1;
        e->title = jsonText(item, "title", NAMING_MAX - 1);
        jsonExtension(item, "container_extension", e->ext);
        const json_t *info = json_object_get(item, "info");
        e->plot = jsonText(info, "plot", 2000);
        e->still = jsonPicture(info, "movie_image");
        if (!e->still)
            e->still = jsonPicture(item, "movie_image");
        if (!e->still)
            e->still = jsonPicture(item, "stream_icon");
        if (!e->still)
            e->still = jsonPicture(info, "cover");
        long long seconds = jsonNumber(info, "duration_secs");
        e->runtime_s = seconds > 0 && seconds < 100000 ? seconds : 0;
    }
}

bool xtreamParseEpisodes(const char *json, XtreamEpisode **out, int *count)
{
    *out = NULL;
    *count = 0;
    json_t *root = json ? json_loads(json, 0, NULL) : NULL;
    const json_t *episodes = json_object_get(root, "episodes");
    if (!json_is_object(episodes) && !json_is_array(episodes)) {
        json_decref(root);
        return false;
    }
    XtreamEpisode *list = calloc(XTREAM_EPISODES_MAX, sizeof(XtreamEpisode));
    if (!list) {
        json_decref(root);
        return false;
    }
    if (json_is_object(episodes)) {  // {"1": [...], "2": [...]}: by season.
        const char *key;
        const json_t *season;
        json_object_foreach((json_t *)episodes, key, season) addEpisodes(season, atoi(key), list, count);
    } else {  // Some servers: [[...], [...]].
        for (size_t s = 0; s < json_array_size(episodes); s++)
            addEpisodes(json_array_get(episodes, s), (int)s + 1, list, count);
    }
    json_decref(root);
    qsort(list, (size_t)*count, sizeof(*list), byEpisode);
    *out = list;
    return true;
}

// "01:30:00" or "90:00" (some servers send no duration_secs): seconds, 0 if it isn't one.
static int64_t clockSeconds(const char *text)
{
    int64_t total = 0;
    int parts = 0;
    for (const char *p = text; p && *p; parts++) {
        if (!isdigit((unsigned char)*p) || parts >= 3)
            return 0;
        char *end;
        long part = strtol(p, &end, 10);
        total = total * 60 + part;
        if (*end == ':')
            end++;
        else if (*end)
            return 0;
        p = end;
    }
    return parts >= 2 ? total : 0;
}

bool xtreamParseFilmInfo(const char *json, XtreamFilmInfo *out)
{
    memset(out, 0, sizeof(*out));
    json_t *root = json ? json_loads(json, 0, NULL) : NULL;
    const json_t *info = json_object_get(root, "info");
    bool ok = json_is_object(info) || (json_is_array(info) && json_is_object(json_object_get(root, "movie_data")));
    if (json_is_object(info)) {
        out->plot = jsonText(info, "plot", 2000);
        if (!out->plot)
            out->plot = jsonText(info, "description", 2000);
        out->genre = jsonText(info, "genre", 200);
        out->backdrop = jsonBackdrop(info);
        long long seconds = jsonNumber(info, "duration_secs");
        if (seconds <= 0) {
            const json_t *clock = json_object_get(info, "duration");
            seconds = json_is_string(clock) ? clockSeconds(json_string_value(clock)) : 0;
        }
        out->runtime_s = seconds > 0 && seconds < 100000 ? seconds : 0;
    }
    json_decref(root);
    return ok;
}

void xtreamFilmInfoFree(XtreamFilmInfo *info)
{
    free(info->plot);
    free(info->genre);
    free(info->backdrop);
    memset(info, 0, sizeof(*info));
}

XtreamFilm *xtreamFindFilm(XtreamCatalog *c, long long film_id)
{
    for (int i = 0; i < c->film_count; i++)
        if (c->films[i].id == film_id)
            return &c->films[i];
    return NULL;
}

void xtreamFilmSetInfo(XtreamCatalog *c, long long film_id, XtreamFilmInfo *info)
{
    XtreamFilm *f = xtreamFindFilm(c, film_id);
    if (!f) {
        if (info)
            xtreamFilmInfoFree(info);
        return;
    }
    xtreamFilmInfoFree(&f->info);
    if (info) {
        f->info = *info;
        memset(info, 0, sizeof(*info));
    }
    f->info_state = info ? XTREAM_INFO_READ : XTREAM_INFO_FAILED;
}

void xtreamCatalogKeepInfo(XtreamCatalog *to, XtreamCatalog *from)
{
    for (int i = 0; i < from->film_count; i++) {  // Few were read: one look through to for each.
        XtreamFilm *old = &from->films[i];
        if (old->info_state != XTREAM_INFO_READ)
            continue;
        XtreamFilm *f = xtreamFindFilm(to, old->id);
        if (f && f->info_state == XTREAM_INFO_UNREAD) {
            xtreamFilmInfoFree(&f->info);
            f->info = old->info;
            f->info_state = XTREAM_INFO_READ;
            memset(&old->info, 0, sizeof(old->info));
            old->info_state = XTREAM_INFO_UNREAD;
        }
    }
}

XtreamShow *xtreamFindShow(XtreamCatalog *c, long long show_id)
{
    for (int i = 0; i < c->show_count; i++)
        if (c->shows[i].id == show_id)
            return &c->shows[i];
    return NULL;
}

void xtreamShowSetEpisodes(XtreamCatalog *c, long long show_id, XtreamEpisode *episodes, int count)
{
    XtreamShow *s = xtreamFindShow(c, show_id);
    if (!s) {
        xtreamEpisodesFree(episodes, count);
        return;
    }
    xtreamEpisodesFree(s->episodes, s->episode_count);
    s->episodes = episodes;
    s->episode_count = episodes ? count : 0;
    s->state = episodes && count > 0 ? XTREAM_EPISODES_READ : XTREAM_EPISODES_FAILED;
}

// --- Locations ---

bool xtreamIsLocation(const char *location)
{
    return !strncmp(location, XTREAM_PREFIX, sizeof(XTREAM_PREFIX) - 1);
}

bool xtreamLocation(char *out, size_t size, const char *kind, long long id, const char *ext)
{
    int n = ext && ext[0] ? snprintf(out, size, XTREAM_PREFIX "%s/%lld.%s", kind, id, ext)
                          : snprintf(out, size, XTREAM_PREFIX "%s/%lld", kind, id);
    return n > 0 && (size_t)n < size;
}

bool xtreamParseLocation(const char *location, char *kind, size_t kind_size, long long *id, char *ext,
                         size_t ext_size)
{
    if (!xtreamIsLocation(location))
        return false;
    const char *p = location + sizeof(XTREAM_PREFIX) - 1, *slash = strchr(p, '/');
    if (!slash || slash == p || (size_t)(slash - p) >= kind_size)
        return false;
    snprintf(kind, kind_size, "%.*s", (int)(slash - p), p);
    char *end;
    *id = strtoll(slash + 1, &end, 10);
    if (*id <= 0 || end == slash + 1)
        return false;
    if (*end == '\0') {
        snprintf(ext, ext_size, "%s", "");
        return true;
    }
    if (*end != '.' || !end[1] || strlen(end + 1) >= ext_size)
        return false;
    for (const char *q = end + 1; *q; q++)
        if (!isalnum((unsigned char)*q))
            return false;
    snprintf(ext, ext_size, "%s", end + 1);
    return true;
}

long long xtreamFilmOf(const char *location)
{
    char kind[16], ext[8];
    long long id;
    return xtreamParseLocation(location, kind, sizeof(kind), &id, ext, sizeof(ext)) && !strcmp(kind, "movie")
               ? id
               : -1;
}

long long xtreamStandInShow(const char *location)
{
    char kind[16], ext[8];
    long long id;
    return xtreamParseLocation(location, kind, sizeof(kind), &id, ext, sizeof(ext)) && !strcmp(kind, "show")
               ? id
               : -1;
}

// --- The library ---

static void posterKey(char *out, size_t size, const char *url)
{
    snprintf(out, size, "%s%s", url ? XTREAM_POSTER_PREFIX : "", url ? url : "");
}

static void addFilm(Library *lib, const XtreamFilm *f)
{
    char path[LIBRARY_PATH_MAX], art[POSTER_MAX], backdrop[POSTER_MAX];
    if (!xtreamLocation(path, sizeof(path), "movie", f->id, f->ext))
        return;
    posterKey(backdrop, sizeof(backdrop), f->info.backdrop);
    VideoName name;
    memset(&name, 0, sizeof(name));
    snprintf(name.title, sizeof(name.title), "%s", f->name);
    name.year = f->year;
    posterKey(art, sizeof(art), f->poster);
    LibraryRemote remote = {.art = art, .in_collection = 0, .in_group = f->group + 1,
        .rating=f->rating,.mature=f->mature,.uhd=f->uhd,.hdr=f->hdr,.popularity=f->popularity,
        .language={f->language[0],f->language[1],0}, .overview = f->info.plot,
                            .runtime_ns = f->info.runtime_s * 1000000000ll, .genres = f->info.genre,
                            .backdrop = backdrop};
    libraryAddRemote(lib, path, &name, 0, f->added, &remote);
}

static void addShow(Library *lib, const XtreamShow *s, const char *unread, const char *failed)
{
    char path[LIBRARY_PATH_MAX], art[POSTER_MAX], backdrop[POSTER_MAX];
    posterKey(art, sizeof(art), s->cover);
    posterKey(backdrop, sizeof(backdrop), s->backdrop);
    VideoName name;
    memset(&name, 0, sizeof(name));
    name.is_episode = true;
    name.year = s->year;
    snprintf(name.show, sizeof(name.show), "%s", s->name);
    if (s->state != XTREAM_EPISODES_READ) {  // A stand-in until they're read.
        if (!xtreamLocation(path, sizeof(path), "show", s->id, NULL))
            return;
        name.season = name.episode = 1;
        snprintf(name.title, sizeof(name.title), "%s", s->state == XTREAM_EPISODES_FAILED ? failed : unread);
        LibraryRemote remote = {.series_art = art, .overview = s->plot, .in_group = s->group + 1,
        .sourceSeries=s->id,.rating=s->rating,.mature=s->mature,.uhd=s->uhd,.hdr=s->hdr,.popularity=s->popularity,
        .language={s->language[0],s->language[1],0},
                                .genres = s->genre, .series_overview = s->plot, .backdrop = backdrop};
        libraryAddRemote(lib, path, &name, 0, s->added, &remote);
        return;
    }
    for (int i = 0; i < s->episode_count; i++) {
        const XtreamEpisode *e = &s->episodes[i];
        if (!xtreamLocation(path, sizeof(path), "series", e->id, e->ext))
            continue;
        name.season = e->season;
        name.episode = e->episode;
        snprintf(name.title, sizeof(name.title), "%s", e->title ? e->title : "");
        char preview[POSTER_MAX];
        posterKey(preview, sizeof(preview), e->still);
        LibraryRemote remote = {.art = e->still ? preview : (backdrop[0] ? backdrop : art),
                                .series_art = art, .overview = e->plot ? e->plot : s->plot,
                                .runtime_ns = e->runtime_s * 1000000000ll, .in_group = s->group + 1,
        .sourceSeries=s->id,.rating=s->rating,.mature=s->mature,.uhd=s->uhd,.hdr=s->hdr,.popularity=s->popularity,
        .language={s->language[0],s->language[1],0},
                                .genres = s->genre, .series_overview = i == 0 ? s->plot : NULL,
                                .backdrop = backdrop};
        libraryAddRemote(lib, path, &name, 0, s->added, &remote);
    }
}

void xtreamFillLibrary(Library *lib, const XtreamCatalog *c, const char *unread, const char *failed)
{
    for (int i = 0; i < c->film_count; i++)
        addFilm(lib, &c->films[i]);
    for (int i = 0; i < c->show_count; i++)
        addShow(lib, &c->shows[i], unread, failed);
}

// --- The account ---

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static XtreamAccount g_account;
static bool g_has_account, g_any_certificate;

void xtreamVodSetAccount(const XtreamAccount *a, bool any_certificate)
{
    pthread_mutex_lock(&g_lock);
    memset(&g_account, 0, sizeof(g_account));
    g_has_account = a != NULL;
    if (a)
        g_account = *a;
    g_any_certificate = any_certificate;
    pthread_mutex_unlock(&g_lock);
}

bool xtreamVodAnyCertificate(void)
{
    pthread_mutex_lock(&g_lock);
    bool any = g_any_certificate;
    pthread_mutex_unlock(&g_lock);
    return any;
}

bool xtreamVodApiUrl(const char *action, const char *extra, char *out, size_t size)
{
    pthread_mutex_lock(&g_lock);
    bool ok = g_has_account && xtreamApiUrl(&g_account, action, extra, out, size);
    pthread_mutex_unlock(&g_lock);
    return ok;
}

bool xtreamVodStreamRequest(const char *location, char *url, size_t url_size, char *authorization,
                            size_t auth_size)
{
    char kind[16], ext[8];
    long long id;
    if (auth_size > 0)
        authorization[0] = '\0';
    if (!xtreamParseLocation(location, kind, sizeof(kind), &id, ext, sizeof(ext)) || !ext[0] ||
        (strcmp(kind, "movie") && strcmp(kind, "series")))
        return false;
    pthread_mutex_lock(&g_lock);
    bool ok = g_has_account && xtreamStreamUrl(&g_account, kind, id, ext, url, url_size);
    pthread_mutex_unlock(&g_lock);
    return ok;
}

XtPlayback xtreamPlayback(const char *path)
{
    char kind[16], ext[8];
    long long id;
    if (!xtreamParseLocation(path, kind, sizeof(kind), &id, ext, sizeof(ext)) ||
        (strcmp(kind,"movie") && strcmp(kind,"series")) || !*ext)
        return XT_PLAY_NATIVE;
    if (!strcasecmp(ext,"m3u8") || !strcasecmp(ext,"m3u")) return XT_PLAY_PLAYLIST;
    static const char *const native[] = {"mp4","m4v","mov","mkv","webm","ts","mts","m2ts","3gp","3g2"};
    for (size_t i=0; i<sizeof(native)/sizeof(*native); ++i)
        if (!strcasecmp(ext,native[i])) return XT_PLAY_NATIVE;
    return XT_PLAY_CONVERT;
}

bool xtreamTitleIsUhd(const char *name)
{
    static const char *const tags[] = {"4k", "uhd", "2160p", "3840x2160"};
    if (!name)
        return false;
    for (const char *p = name; *p; p++) {
        if (p != name && isalnum((unsigned char)p[-1]))
            continue;
        for (size_t i = 0; i < sizeof(tags) / sizeof(*tags); i++) {
            size_t n = strlen(tags[i]);
            if (!strncasecmp(p, tags[i], n) && !isalnum((unsigned char)p[n]))
                return true;
        }
    }
    return false;
}

bool xtreamVodRelayRequest(const char *location, int64_t start_ns, char *out, size_t size)
{
    char kind[16], ext[8];
    long long id;
    if (!size || !out)
        return false;
    out[0] = 0;
    if (start_ns < 0 || start_ns >= 86400000000000LL ||
        !xtreamParseLocation(location, kind, sizeof(kind), &id, ext, sizeof(ext)) ||
        (strcmp(kind, "movie") && strcmp(kind, "series")) || !ext[0])
        return false;
    pthread_mutex_lock(&g_lock);
    bool ok = g_has_account && !strcmp(g_account.server, "http://192.168.2.2:8791") &&
              g_account.user[0] && g_account.password[0];
    if (ok) {
        XtreamAccount mac = g_account;
        snprintf(mac.server, sizeof(mac.server), "http://192.168.2.2:8788/__ounce/v1/%lld",
                 (long long)(start_ns / 1000000));
        ok = xtreamStreamUrl(&mac, kind, id, ext, out, size);
        memset(&mac, 0, sizeof(mac));
    }
    pthread_mutex_unlock(&g_lock);
    if (!ok)
        memset(out, 0, size);
    return ok;
}
