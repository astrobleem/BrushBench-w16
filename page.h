#ifndef BB_PAGE_H
#define BB_PAGE_H
#include "codec.h"
#define BB_PAGE_TEXT 24
#define BB_PAGE_STORE 72
enum { BB_TOP, BB_BOTTOM, BB_LEFT, BB_RIGHT };
typedef struct {
    unsigned margin[4];
    int landscape;
    char header[BB_PAGE_TEXT+1], footer[BB_PAGE_TEXT+1];
} BBPage;
void bb_page_default(BBPage *);
int bb_page_read(const char *,BBPage *);
void bb_page_record(const BBPage *,char *);
int bb_page_valid(const BBPage *);
int bb_page_number(const char *);
int bb_page_name(char *);
int bb_page_write(const BBPage *,Image *,void *,WriteBytes);
#endif
