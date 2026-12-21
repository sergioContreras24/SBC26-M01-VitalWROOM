#ifndef TEXT_H
#define TEXT_H

#include <stddef.h>
#include <string.h>

static inline void text_copy(char *destination, size_t destination_size, const char *source)
{
    if (destination_size == 0) {
        return;
    }

    size_t length = (source != NULL) ? strnlen(source, destination_size - 1) : 0;

    if (length > 0) {
        memcpy(destination, source, length);
    }
    destination[length] = '\0';
}

#endif
