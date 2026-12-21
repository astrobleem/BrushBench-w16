#include "imageunits.h"

int bb_unit_dpi(int dpi){return dpi>=10&&dpi<=1000;}

/* Retail displays/parses the first two decimal places. Further typed
 * digits are accepted but ignored; pels require a whole number. */
U32 bb_unit_parse(const char *s,unsigned unit)
{
    U32 whole=0;
    unsigned fraction=0,denominator=1,digits=0;
    int decimal=0;
    if(unit>BB_UNIT_PEL)return BB_UNIT_BAD;
    for(;*s;s++){
        if(*s=='.'&&!decimal&&unit!=BB_UNIT_PEL){decimal=1;continue;}
        if(*s<'0'||*s>'9')return BB_UNIT_BAD;
        digits++;
        if(decimal){
            if(denominator<100){
                denominator*=10;
                fraction=fraction*10+(*s-'0');
            }
        }else{
            whole=whole*10+(*s-'0');
            if(whole>999)return BB_UNIT_BAD;
        }
    }
    if(!digits)return BB_UNIT_BAD;
    return unit==BB_UNIT_PEL?whole:whole*100+fraction*(100/denominator);
}

/* The original goes through hundredths of an inch, even between cm and
 * pels. Radio displays round to nearest; OK in a physical mode truncates
 * the resulting pels. Always use the device's per-axis logical DPI. */
unsigned bb_unit_convert(U32 value,unsigned from,unsigned to,unsigned dpi,int nearest)
{
    U32 inches;
    if(from>BB_UNIT_PEL||to>BB_UNIT_PEL||
       value>(from==BB_UNIT_PEL?999UL:99999UL))return BB_UNIT_SHIFT_LIMIT;
    if(from==to)return value<BB_UNIT_SHIFT_LIMIT?(unsigned)value:BB_UNIT_SHIFT_LIMIT;
    if(!bb_unit_dpi((int)dpi))return BB_UNIT_SHIFT_LIMIT;
    if(from==BB_UNIT_IN)inches=value;
    else if(from==BB_UNIT_CM)inches=(value*100+127)/254;
    else inches=(value*100+dpi/2)/dpi;
    if(to==BB_UNIT_IN)value=inches;
    else if(to==BB_UNIT_CM)value=(inches*254+50)/100;
    else value=(inches*dpi+(nearest?50:0))/100;
    return value<BB_UNIT_SHIFT_LIMIT?(unsigned)value:BB_UNIT_SHIFT_LIMIT;
}

