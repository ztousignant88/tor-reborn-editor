#pragma once
/* Caller validates the stock body digest first, and the output digest on return. */
int pf_rebuild(unsigned actor,const unsigned char *src,unsigned length,unsigned char *dst,unsigned expected);
/* A rectangle in PSP pixels (a quarter of the Reborn sheet): x, y, width, height. */
typedef unsigned short PfCell[4];
/* One animation sheet, rewritten in place: >0 changed, 0 same, <0 refused.
 * actor<0 is for objects. The caller checks the digests here as well. */
int pf_sheet(int actor,unsigned char *data,unsigned size,const PfCell *cells,unsigned count);
