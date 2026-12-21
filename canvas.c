#include "canvas.h"
#include <string.h>

static int present(const Image *p,unsigned page)
{
    return (p->written[page>>3]&(1U<<(page&7U)))!=0;
}
static void remember_page(Image *p,unsigned page)
{
    p->written[page>>3]|=(U8)(1U<<(page&7U));
}
static unsigned chunk(const Image *p){return p->w*BB_PAGE_ROWS;}

void bb_attach(Image *p,void *handle,BlockIO io)
{
    memset(p,0,sizeof *p);
    p->handle=handle;p->io=io;p->page=-1;
}
int bb_size(Image *p,unsigned w,unsigned h)
{
    if(!w||w>BB_W||!h||h>BB_H||!p->io)return 0;
    p->w=w;p->h=h;
    p->n=0;p->fileDepth=0;p->page=-1;
    p->modified=p->error=0;
    p->backup=0;
    memset(p->written,0,sizeof p->written);
    return 1;
}
int bb_sync(Image *p)
{
    unsigned n=chunk(p);
    if(p->error)return 0;
    if(p->modified){
        if(p->page<0||!p->io(p->handle,(U32)p->page*n,p->row,n,1)){
            p->error=1;return 0;
        }
        remember_page(p,(unsigned)p->page);
        p->modified=0;
    }
    return 1;
}
static int restore(Image *p,unsigned page)
{
    unsigned n=chunk(p);
    if(p->page==(int)page)return !p->error;
    if(!bb_sync(p))return 0;
    if(present(p,page)){
        if(!p->io(p->handle,(U32)page*n,p->row,n,0)){
            p->error=1;return 0;
        }
    }else memset(p->row,0,n);
    p->page=(int)page;
    return 1;
}
U8 *bb_row(Image *p,unsigned y,int write)
{
    unsigned page=y/BB_PAGE_ROWS,n=chunk(p);
    Image *old=p->backup;
    if(y>=p->h||!restore(p,page))return 0;
    if(write){
        if(old&&!present(old,page)){
            if(!old->io(old->handle,(U32)page*n,p->row,n,1)){
                old->error=1;
                return 0;
            }
            remember_page(old,page);
            if(old->page==(int)page)old->page=-1;
        }
        p->modified=1;
    }
    return p->row+(y%BB_PAGE_ROWS)*p->w;
}
int bb_prepare_undo(Image *p,Image *old)
{
    if(p==old||!p->io||!bb_size(old,p->w,p->h))return 0;
    old->n=p->n;
    memcpy(old->rgb,p->rgb,p->n*sizeof p->rgb[0]);
    p->backup=old;
    return 1;
}
int bb_apply_undo(Image *p,Image *old)
{
    unsigned q,n=chunk(p);
    if(p==old||old->w!=p->w||old->h!=p->h||old->error||p->error)return 0;
    p->backup=0;
    for(q=0;q<(p->h+BB_PAGE_ROWS-1)/BB_PAGE_ROWS;q++){
        if(present(old,q)){
            if(!restore(old,q)||!restore(p,q))return 0;
            memcpy(p->row,old->row,n);
            p->modified=1;
        }
    }
    memcpy(p->rgb,old->rgb,old->n*sizeof p->rgb[0]);
    p->n=old->n;
    return 1;
}
int bb_restore_span(Image *p,Image *old,unsigned y,unsigned x,unsigned end)
{
    U8 *line,*prior;
    if(p==old||p->w!=old->w||p->h!=old->h||end>p->w||x>end||y>=p->h)return 0;
    if(!present(old,y/BB_PAGE_ROWS))return !old->error;
    prior=bb_row(old,y,0);
    line=bb_row(p,y,1);
    if(!line||!prior)return 0;
    memcpy(line+x,prior+x,end-x);
    return 1;
}
int bb_same(Image *a,Image *b)
{
    unsigned y;
    if(a->w!=b->w||a->h!=b->h||a->n!=b->n||
       memcmp(a->rgb,b->rgb,a->n*sizeof a->rgb[0]))return 0;
    for(y=0;y<a->h;y++){
        U8 *first=bb_row(a,y,0),*second=bb_row(b,y,0);
        if(!first||!second||memcmp(first,second,a->w))return 0;
    }
    return 1;
}
