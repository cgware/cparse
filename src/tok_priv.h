#ifndef TOK_PRIV_H
#define TOK_PRIV_H

#include "tok.h"

static inline uint tok_type_mask(uint type)
{
	return type < __TOK_MAX ? 1u << type : 0;
}

#endif
