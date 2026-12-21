#include "bucket.h"

#define SPILL 96
#define PACK 1023UL
static U32 stack[SPILL];
typedef struct {
    Image *work;
    unsigned n;
    int top,bottom,minX,maxX;
    U32 blocks,spans,max;
} Queue;
static int push(Queue *q,int x0,int x1,int y)
{
    if(q->spans>=q->max)return 0;
    if(q->n==SPILL){
        if(!q->work->io(q->work->handle,q->blocks*sizeof stack,(U8*)stack,sizeof stack,1))return 0;
        ++q->blocks;q->n=0;
    }
    stack[q->n++]=(U32)x0|((U32)x1<<10)|((U32)y<<20);
    ++q->spans;
    return 1;
}
static int pop(Queue *q,U32 *v)
{
    if(!q->n){
        if(!q->blocks)return 0;
        --q->blocks;
        if(!q->work->io(q->work->handle,q->blocks*sizeof stack,(U8*)stack,sizeof stack,0))return -1;
        q->n=SPILL;
    }
    *v=stack[--q->n];
    return 1;
}
/* The ordinary roller retains its original palette-index matching. The
 * patterned roller also joins duplicate entries of the same RGB color. */
static int target(const Image *im,U8 candidate,U8 old,int logical)
{
    return candidate==old||(logical&&im->rgb[candidate]==im->rgb[old]);
}
static int mark_span(Image *im,Queue *q,U8 *line,int x,int y,U8 old,U8 ink,int *after,int logical)
{
    int first=x,last=x,i;
    while(first>0&&target(im,line[first-1],old,logical))--first;
    while(last+1<(int)im->w&&target(im,line[last+1],old,logical))++last;
    if(!push(q,first,last,y))return 0;
    if(first<q->minX)q->minX=first;
    if(last>q->maxX)q->maxX=last;
    if(y<q->top)q->top=y;
    if(y>q->bottom)q->bottom=y;
    line=bb_row(im,y,1);
    if(!line)return 0;
    for(i=first;i<=last;i++)line[i]=ink;
    *after=last+1;
    return 1;
}
static int flood(Image *im,Image *work,int x,int y,unsigned ink,const U8 *tile)
{
    U32 span;
    U8 old,*line;
    int status,next,last,j,left,i;
    Image *undo=im->backup;
    Queue q;
    if(im==work||!work->io||!im->w||im->w>BB_W||!im->h||im->h>BB_H||
       x<0||x>=im->w||y<0||y>=im->h||!im->n||im->n>256)return BB_BAD;
    if(tile){
        if(!undo||work==undo||undo==im||undo->w!=im->w||undo->h!=im->h)return BB_BAD;
        for(i=0;i<BB_TILE_SIZE;i++)if(tile[i]>=im->n)return BB_BAD;
    }else if(ink>=im->n)return BB_BAD;
    line=bb_row(im,y,0);
    if(!line)return BB_IO;
    old=line[x];
    if(old>=im->n)return BB_BAD;
    if(tile){
        for(i=0;i<BB_TILE_SIZE&&target(im,tile[i],old,1);i++);
        if(i==BB_TILE_SIZE)return BB_OK;
        ink=tile[i];
    }else if(old==ink)return BB_OK;
    /* The staging image is inactive while filling. Reuse its reservation,
     * not any user's filename or the active/undo backings. */
    if(!bb_size(work,1,1))return BB_IO;
    q.work=work;q.n=0;q.blocks=q.spans=0;q.max=(U32)im->w*im->h;
    q.top=q.bottom=y;q.minX=q.maxX=x;
    if(!mark_span(im,&q,line,x,y,old,(U8)ink,&next,tile!=0))return BB_IO;
    while((status=pop(&q,&span))>0){
        left=(int)(span&PACK);last=(int)((span>>10)&PACK);y=(int)(span>>20);
        for(j=y-1;j<=y+1;j+=2){
            if(j<0||j>=(int)im->h)continue;
            line=bb_row(im,j,0);
            if(!line)return BB_IO;
            for(x=left;x<=last;){
                if(!target(im,line[x],old,tile!=0)){++x;continue;}
                if(!mark_span(im,&q,line,x,j,old,(U8)ink,&next,tile!=0))return BB_IO;
                x=next;
            }
        }
    }
    if(status<0)return BB_IO;
    /* Apply the pattern after traversal: it may contain the original
     * seed color. The paged Undo rows distinguish our marks from the
     * same ink already present in the image. A four-connected region
     * must have touched every row between its vertical bounds. */
    if(tile)for(y=q.top;y<=q.bottom;y++){
        U8 *prior=bb_row(undo,y,0);
        line=bb_row(im,y,1);
        if(!prior||!line)return BB_IO;
        for(x=q.minX;x<=q.maxX;x++)
            if(line[x]==(U8)ink&&target(im,prior[x],old,1))line[x]=tile[BB_PHASE(x,y)];
    }
    return BB_OK;
}
int bb_bucket(Image *im,Image *work,int x,int y,unsigned ink)
{
    return flood(im,work,x,y,ink,0);
}
int bb_bucket_pattern(Image *im,Image *work,int x,int y,const U8 *tile)
{
    return tile?flood(im,work,x,y,0,tile):BB_BAD;
}
