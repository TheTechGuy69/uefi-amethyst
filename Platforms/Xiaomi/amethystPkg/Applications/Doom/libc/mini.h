/* SPDX-License-Identifier: GPL-2.0-or-later
   The small part of a C library that DOOM needs, for a UEFI program without an operating system. */
#ifndef MINI_H
#define MINI_H
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <limits.h>
typedef struct mini_file FILE;
extern FILE mini_out, mini_err;
#define stdout (&mini_out)
#define stderr (&mini_err)
#define stdin ((FILE*)0)
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define ENOENT 2
#define EISDIR 21
extern int errno;
FILE *fopen(const char*, const char*); int fclose(FILE*);
size_t fread(void*, size_t, size_t, FILE*); size_t fwrite(const void*, size_t, size_t, FILE*);
int fseek(FILE*, long, int); long ftell(FILE*); int fflush(FILE*); int feof(FILE*);
int remove(const char*); int rename(const char*, const char*); int mkdir(const char*, int);
int printf(const char*, ...); int fprintf(FILE*, const char*, ...); int vfprintf(FILE*, const char*, va_list);
int snprintf(char*, size_t, const char*, ...); int vsnprintf(char*, size_t, const char*, va_list); int sprintf(char*, const char*, ...);
int puts(const char*); int putchar(int); int fputs(const char*, FILE*); int fputc(int, FILE*); int getchar(void);
int sscanf(const char*, const char*, ...); int fscanf(FILE*, const char*, ...);
void *malloc(size_t); void *calloc(size_t, size_t); void *realloc(void*, size_t); void free(void*);
_Noreturn void exit(int); _Noreturn void abort(void); int atexit(void (*)(void)); char *getenv(const char*); int system(const char*);
int atoi(const char*); double atof(const char*); long strtol(const char*, char**, int); int abs(int);
void *memcpy(void*, const void*, size_t); void *memmove(void*, const void*, size_t); void *memset(void*, int, size_t); int memcmp(const void*, const void*, size_t);
size_t strlen(const char*); char *strcpy(char*, const char*); char *strncpy(char*, const char*, size_t); char *strcat(char*, const char*);
int strcmp(const char*, const char*); int strncmp(const char*, const char*, size_t); int strcasecmp(const char*, const char*); int strncasecmp(const char*, const char*, size_t);
char *strchr(const char*, int); char *strrchr(const char*, int); char *strstr(const char*, const char*); char *strdup(const char*);
int toupper(int); int tolower(int); int isspace(int); int isdigit(int); int isalpha(int); int isprint(int); int isalnum(int); int isupper(int);
double fabs(double);
_Noreturn void mini_assert(const char*, const char*, int);
/* provided by the platform side */
void *plat_alloc(size_t); void plat_free(void*); void plat_print(const char*); _Noreturn void plat_exit(int, const char*);
extern const uint8_t *plat_wad; extern size_t plat_wad_size;
#define WAD_NAME "freedoom1.wad"
#endif
