#ifndef TRIAL11_NATIVE_WRAP_H
#define TRIAL11_NATIVE_WRAP_H

#include <stddef.h>

unsigned r11_site(const void *address);
unsigned r11_site_at(const void *address, size_t offset);
size_t r11_extent(unsigned site);

#endif
