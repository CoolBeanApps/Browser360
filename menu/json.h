#ifndef B360_JSON_H
#define B360_JSON_H
#include <stddef.h>

typedef struct { int start, end, next; char type; } B360JsonToken;
typedef struct { B360JsonToken tokens[4096]; int count; } B360Json;
int b360_json_parse(B360Json *out, const char *text);
int b360_json_key(const B360Json *doc, const char *text, int object, const char *key);
int b360_json_string(const B360Json *doc, const char *text, int token, char *out, size_t cap);
int b360_json_number(const B360Json *doc, const char *text, int token, unsigned *out);
int b360_json_is(const B360Json *doc, const char *text, int token, const char *value);
#endif
