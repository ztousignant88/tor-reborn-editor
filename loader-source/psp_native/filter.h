#pragma once
/* Caller validates the stock body digest first, and the output digest on return. */
int pf_rebuild(unsigned actor,const unsigned char *src,unsigned length,unsigned char *dst,unsigned expected);
