#include "json.h"
#include <ctype.h>
#include <string.h>

typedef struct { B360Json *doc; const char *text; size_t at, len; } Parser;
static void whitespace(Parser *p) { while (p->at < p->len && (p->text[p->at]==' ' || p->text[p->at]=='\n' || p->text[p->at]=='\r' || p->text[p->at]=='\t')) p->at++; }
static int value(Parser *p, int depth)
{
    int index, child, closed;
    char c;
    if (depth > 16 || p->doc->count == 4096) return -1;
    whitespace(p); if (p->at >= p->len) return -1;
    index = p->doc->count++;
    p->doc->tokens[index].start = (int)p->at;
    c = p->text[p->at++];
    p->doc->tokens[index].type = c;
    if (c == '{' || c == '[') {
        whitespace(p);
        if (p->at < p->len && p->text[p->at] == (c=='{'?'}':']')) ++p->at;
        else for (;;) {
            if (c=='{' && (p->at>=p->len || p->text[p->at]!='"')) return -1;
            child=value(p,depth+1); if (child<0) return -1;
            whitespace(p);
            if (c=='{') {
                if (p->at>=p->len || p->text[p->at++]!=':') return -1;
                if (value(p,depth+1)<0) return -1;
                whitespace(p);
            }
            if (p->at>=p->len) return -1;
            if (p->text[p->at] == (c=='{'?'}':']')) { ++p->at; break; }
            if (p->text[p->at++] != ',') return -1;
            whitespace(p);
        }
    } else if (c=='"') {
        closed=0;
        while (p->at<p->len) {
            char d=p->text[p->at++];
            if (d=='"') { closed=1; break; }
            if ((unsigned char)d<32) return -1;
            if (d=='\\') {
                if (p->at>=p->len) return -1;
                d=p->text[p->at++];
                if (d=='u') {
                    int i; for (i=0;i<4;++i) {
                        if (p->at>=p->len || !isxdigit((unsigned char)p->text[p->at++])) return -1;
                    }
                } else if (!strchr("\"\\/bfnrt",d)) return -1;
            }
        }
        if (!closed) return -1;
    } else {
        while (p->at<p->len && p->text[p->at]!=',' && p->text[p->at]!=']' &&
               p->text[p->at]!='}' && !isspace((unsigned char)p->text[p->at])) ++p->at;
        { size_t start=(size_t)p->doc->tokens[index].start, length=p->at-start, i;
          if (!((length==4 && !memcmp(p->text+start,"true",4)) ||
                (length==5 && !memcmp(p->text+start,"false",5)) ||
                (length==4 && !memcmp(p->text+start,"null",4)))) {
              if (!length) return -1;
              for (i=start;i<p->at;++i) if (!isdigit((unsigned char)p->text[i])) return -1;
          }
        }
    }
    p->doc->tokens[index].end=(int)p->at;
    p->doc->tokens[index].next=p->doc->count;
    return index;
}

int b360_json_parse(B360Json *out, const char *text)
{
    Parser p; int root;
    if (!out || !text) return 0;
    p.doc=out; p.text=text; p.at=0; p.len=strlen(text); out->count=0;
    root=value(&p,0); whitespace(&p);
    return root==0 && p.at==p.len;
}

int b360_json_key(const B360Json *doc, const char *text, int object, const char *key)
{
    int at;
    size_t n=strlen(key);
    if (object<0 || object>=doc->count || doc->tokens[object].type!='{') return -1;
    for (at=object+1;at<doc->tokens[object].next;) {
        int data=at+1;
        if (data>=doc->count) return -1;
        if (doc->tokens[at].type=='"' && doc->tokens[at].end-doc->tokens[at].start==(int)n+2 &&
            !strncmp(text+doc->tokens[at].start+1,key,n)) return data;
        at=doc->tokens[data].next;
    }
    return -1;
}

int b360_json_string(const B360Json *doc, const char *text, int token, char *out, size_t cap)
{
    int i, start, end;
    if (token<0 || token>=doc->count || doc->tokens[token].type!='"') return 0;
    start=doc->tokens[token].start+1; end=doc->tokens[token].end-1;
    if (end<start || (size_t)(end-start)>=cap) return 0;
    for (i=start;i<end;++i) if (text[i]=='\\') return 0;
    memcpy(out,text+start,end-start); out[end-start]=0; return 1;
}

int b360_json_is(const B360Json *doc, const char *text, int token, const char *value)
{
    size_t n=strlen(value);
    return token>=0 && token<doc->count && doc->tokens[token].type!='"' &&
           doc->tokens[token].end-doc->tokens[token].start==(int)n &&
           !memcmp(text+doc->tokens[token].start,value,n);
}

int b360_json_number(const B360Json *doc, const char *text, int token, unsigned *out)
{
    unsigned result=0; int i;
    if (token<0 || token>=doc->count || !out) return 0;
    for (i=doc->tokens[token].start;i<doc->tokens[token].end;++i) {
        unsigned digit=(unsigned)(text[i]-'0');
        if (digit>9 || result>(0xFFFFFFFFU-digit)/10) return 0;
        result=result*10+digit;
    }
    if (i==doc->tokens[token].start) return 0;
    *out=result; return 1;
}
