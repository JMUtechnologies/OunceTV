#include "ounce_slots.h"
#include <stdio.h>
#include <string.h>

bool ounceSlotsValid(const char *s)
{
    return s && strlen(s)==4 && strspn(s,"123456789")>=3 && (s[3]=='0'||s[3]=='1');
}

void ounceFileName(char *out,size_t size,const char *name,const char *slots)
{
    if (!strcmp(name,"iptv.txt") && slots[0]!='1')
        snprintf(out,size,"s%c-iptv.txt",slots[0]);
    else if (!strcmp(name,"iptv_marks.txt") && strncmp(slots,"111",3))
        snprintf(out,size,"%.3s-iptv_marks.txt",slots);
    else if ((!strcmp(name,"watched.txt") || !strcmp(name,"resume.txt") || !strcmp(name,"tracks.txt")) &&
             strncmp(slots,"11",2))
        snprintf(out,size,"%.2s-%s",slots,name);
    else snprintf(out,size,"%s",name);
}
