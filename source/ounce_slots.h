#pragma once
#include <stdbool.h>
#include <stddef.h>
bool ounceSlotsValid(const char *s);
void ounceFileName(char *out,size_t size,const char *name,const char *slots);
