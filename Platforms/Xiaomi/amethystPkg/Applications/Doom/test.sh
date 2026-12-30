#!/bin/bash
# host tests for the button logic and the mini C library
set -e; cd "$(dirname "$0")"; mkdir -p build; D=${DOOM_SRC:-doomgeneric/doomgeneric}
gcc -fsanitize=address,undefined -O1 -Wall -I. -I$D test_keymap.c -o build/tk && build/tk
cat > build/shim.c <<'S'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
int real_puts(const char*s){return puts(s);} void*real_malloc(unsigned long n){return malloc(n);} void real_free(void*p){free(p);} void real_exit(int c){exit(c);} int real_strcmp(const char*a,const char*b){return strcmp(a,b);} int real_snprintf(char*o,size_t n,const char*f,...){va_list a;va_start(a,f);int r=vsnprintf(o,n,f,a);va_end(a);return r;}
S
gcc -c -w build/shim.c -o build/shim.o
for x in $(grep -oE '\b(fopen|fclose|fread|fwrite|fseek|ftell|fflush|feof|remove|rename|mkdir|printf|fprintf|vfprintf|snprintf|vsnprintf|sprintf|puts|putchar|fputs|fputc|getchar|sscanf|fscanf|malloc|calloc|realloc|free|exit|abort|atexit|getenv|system|atoi|atof|strtol|abs|memcpy|memmove|memset|memcmp|strlen|strcpy|strncpy|strcat|strcmp|strncmp|strcasecmp|strncasecmp|strchr|strrchr|strstr|strdup|toupper|tolower|isspace|isdigit|isalpha|isprint|isalnum|isupper|fabs|errno)\b' libc/mini.h | sort -u); do DEF="$DEF -D$x=my_$x"; done
clang -w -ffreestanding -fno-builtin -fsanitize=address,undefined -g -nostdinc -isystem $(clang -print-resource-dir)/include -Ilibc $DEF mini.c test_mini.c build/shim.o -o build/tm; build/tm
