#include "prs.h"

#include "log.h"
#include "mem.h"
#include "tok_priv.h"

typedef enum prs_node_type_e {
	PRS_NODE_UNKNOWN,
	PRS_NODE_RULE,
	PRS_NODE_TOKEN,
	PRS_NODE_LITERAL,
} prs_node_type_t;

typedef struct prs_node_data_s {
	prs_node_type_t type;
	union {
		stx_node_t rule;
		tok_t literal;
		tok_t tok;
	} val;
} prs_node_data_t;

prs_t *prs_init(prs_t *prs, uint nodes_cap, alloc_t alloc)
{
	if (prs == NULL) {
		return NULL;
	}

	if (tree_init(&prs->nodes, nodes_cap, sizeof(prs_node_data_t), alloc) == NULL) {
		log_error("cparse.prs", "failed to initialize nodes tree");
		return NULL;
	}

	return prs;
}

void prs_free(prs_t *prs)
{
	if (prs == NULL) {
		return;
	}

	alloc_free(&prs->nodes.alloc, prs->parse_fail, prs->parse_fail_size);
	tree_free(&prs->nodes);
}

void prs_reset(prs_t *prs, uint cnt)
{
	if (prs == NULL) {
		return;
	}

	tree_reset(&prs->nodes, cnt);
}

int prs_node_rule(prs_t *prs, stx_node_t rule, prs_node_t *node)
{
	if (prs == NULL) {
		return 1;
	}

	if (stx_get_node(prs->stx, rule) == NULL) {
		log_error("cparse.prs", "invalid rule: %d", rule);
		return 1;
	}

	prs_node_data_t *data = tree_node(&prs->nodes, node);
	if (data == NULL) {
		log_error("cparse.prs", "failed to add rule node");
		return 1;
	}

	*data = (prs_node_data_t){
		.type	  = PRS_NODE_RULE,
		.val.rule = rule,
	};

	return 0;
}

int prs_node_tok(prs_t *prs, tok_t tok, prs_node_t *node)
{
	if (prs == NULL) {
		return 1;
	}

	prs_node_data_t *data = tree_node(&prs->nodes, node);
	if (data == NULL) {
		log_error("cparse.prs", "failed to add tok node");
		return 1;
	}

	*data = (prs_node_data_t){
		.type	 = PRS_NODE_TOKEN,
		.val.tok = tok,
	};

	return 0;
}

int prs_node_lit(prs_t *prs, size_t start, uint len, prs_node_t *node)
{
	if (prs == NULL) {
		return 1;
	}

	prs_node_data_t *data = tree_node(&prs->nodes, node);
	if (data == NULL) {
		log_error("cparse.prs", "failed to add tok node");
		return 1;
	}

	*data = (prs_node_data_t){
		.type	     = PRS_NODE_LITERAL,
		.val.literal = {.start = start, .len = len},
	};

	return 0;
}

int prs_add_node(prs_t *prs, prs_node_t parent, prs_node_t node)
{
	if (prs == NULL) {
		return 1;
	}

	return tree_add(&prs->nodes, parent, node);
}

int prs_remove_node(prs_t *prs, prs_node_t node)
{
	if (prs == NULL) {
		return 1;
	}

	return tree_remove(&prs->nodes, node);
}

int prs_get_rule(const prs_t *prs, prs_node_t parent, stx_node_t rule, prs_node_t *node)
{
	if (prs == NULL) {
		return 1;
	}

	prs_node_t child;
	const prs_node_data_t *data;
	tree_foreach_child(&prs->nodes, parent, child, data)
	{
		switch (data->type) {
		case PRS_NODE_RULE:
			if (data->val.rule == rule) {
				if (node) {
					*node = child;
				}
				return 0;
			}
			break;
		default: break;
		}
	}

	return 1;
}

int prs_get_str(const prs_t *prs, prs_node_t parent, tok_t *out)
{
	if (prs == NULL || out == NULL) {
		return 1;
	}

	prs_node_t child;
	const prs_node_data_t *data;
	tree_foreach_child(&prs->nodes, parent, child, data)
	{
		switch (data->type) {
		case PRS_NODE_RULE: prs_get_str(prs, child, out); break;
		case PRS_NODE_TOKEN: {
			out->start = (out->len == 0 ? data->val.tok.start : out->start);
			out->len += data->val.tok.len;
			break;
		}
		case PRS_NODE_LITERAL: {
			out->start = (out->len == 0 ? data->val.literal.start : out->start);
			out->len += data->val.literal.len;
			break;
		}
		default: log_error("cparse.prs", "unexpected node: %d", data->type); break;
		}
	}

	return 0;
}

typedef struct prs_parse_err_s {
	stx_node_t rule;
	uint tok;
	stx_node_t exp;
	byte failed : 1;
	byte node_failed : 1;
} prs_parse_err_t;

static int prs_parse_rule(prs_t *prs, stx_node_t rule_id, uint *off, prs_node_t node, prs_parse_err_t *err);
static int prs_parse_terms(prs_t *prs, stx_node_t rule, stx_node_t terms, uint *off, prs_node_t *first, prs_parse_err_t *err);

static int prs_cache_prepare(prs_t *prs)
{
	if (prs == NULL || prs->lex == NULL || prs->stx == NULL) {
		return 1; // LCOV_EXCL_LINE
	}

	size_t stride = prs->lex->src.len + 1;
	size_t bits   = (size_t)prs->stx->nodes.cnt * stride;
	size_t size   = (bits + 7) / 8;
	if (bits == 0 || size == 0) {
		return 1;
	}

	if (size > prs->parse_fail_size) {
		alloc_free(&prs->nodes.alloc, prs->parse_fail, prs->parse_fail_size);
		prs->parse_fail = alloc_alloc(&prs->nodes.alloc, size);
		if (prs->parse_fail == NULL) {
			prs->parse_fail_size   = 0;
			prs->parse_fail_stride = 0;
			log_error("cparse.prs", "failed to allocate parse failure cache");
			return 1;
		}
		prs->parse_fail_size = size;
	}

	prs->parse_fail_stride = (uint)stride;
	prs->parse_fail_bits   = bits;
	mem_set(prs->parse_fail, 0, prs->parse_fail_size);
	return 0;
}

static int prs_cache_failed(const prs_t *prs, stx_node_t rule, uint off)
{
	if (prs == NULL || prs->parse_fail == NULL || rule >= prs->stx->nodes.cnt || off >= prs->parse_fail_stride) {
		return 0; // LCOV_EXCL_LINE
	}
	size_t bit = (size_t)rule * prs->parse_fail_stride + off;
	if (bit >= prs->parse_fail_bits) {
		return 0; // LCOV_EXCL_LINE
	}
	return (prs->parse_fail[bit / 8] & (byte)(1 << (bit % 8))) != 0;
}

static void prs_cache_fail(prs_t *prs, stx_node_t rule, uint off)
{
	if (prs == NULL || prs->parse_fail == NULL || rule >= prs->stx->nodes.cnt || off >= prs->parse_fail_stride) {
		return; // LCOV_EXCL_LINE
	}
	size_t bit = (size_t)rule * prs->parse_fail_stride + off;
	if (bit >= prs->parse_fail_bits) {
		return; // LCOV_EXCL_LINE
	}
	prs->parse_fail[bit / 8] |= (byte)(1 << (bit % 8));
}

static void prs_diag_report(prs_t *prs, const char *phase, stx_node_t rule, stx_node_t term, uint off)
{
	if (prs == NULL || !prs->diag.enabled) {
		return; // LCOV_EXCL_LINE
	}

	if (off > prs->diag.max_off) {
		prs->diag.max_off = off;
	}
	log_debug("cparse.prs",
		  "prs_parse: %s rule=%u term=%u off=%u max_off=%u nodes=%u rule_calls=%u term_calls=%u term_rule=%u term_tok=%u "
		  "term_lit=%u term_or=%u backtracks=%u memo_hits=%u memo_stores=%u",
		  phase,
		  rule,
		  term,
		  off,
		  prs->diag.max_off,
		  prs->nodes.cnt,
		  prs->diag.rule_calls,
		  prs->diag.term_calls,
		  prs->diag.term_rule_calls,
		  prs->diag.term_tok_calls,
		  prs->diag.term_lit_calls,
		  prs->diag.term_or_calls,
		  prs->diag.backtracks,
		  prs->diag.memo_hits,
		  prs->diag.memo_stores);
}

static void prs_parse_diag_tick(prs_t *prs, stx_node_t rule, stx_node_t term, uint off)
{
	if (prs == NULL || !prs->diag.enabled) {
		return; // LCOV_EXCL_LINE
	}
	if (off > prs->diag.max_off) {
		prs->diag.max_off = off;
	}
	if (prs->diag.term_calls >= prs->diag.next_report) {
		prs_diag_report(prs, "progress", rule, term, off);
		prs->diag.next_report += 50000;
	}
}

static int prs_parse_alternative(prs_t *prs, stx_node_t rule, stx_node_t terms, uint *off, prs_node_t *first, prs_parse_err_t *err)
{
	uint nodes_cnt = prs->nodes.cnt;
	if (prs_parse_terms(prs, rule, terms, off, first, err)) {
		arr_reset(&prs->nodes, nodes_cnt);
		return 1;
	}

	return 0;
}

static int prs_parse_term(prs_t *prs, stx_node_t rule, stx_node_t term_id, uint *off, prs_node_t *first, prs_parse_err_t *err)
{
	const stx_node_data_t *term = stx_get_node(prs->stx, term_id);
	prs->diag.term_calls++;
	prs_parse_diag_tick(prs, rule, term_id, *off);

	switch (term->type) {
	case STX_RULE: return 0;
	case STX_TERM_RULE: {
		prs->diag.term_rule_calls++;
		uint nodes_cnt = prs->nodes.cnt;
		uint cur       = *off;
		prs_node_t child;
		if (prs_node_rule(prs, term->val.rule, &child)) {
			err->node_failed = 1;
			return 1;
		}

		if (prs_parse_rule(prs, term->val.rule, off, child, err)) {
			prs->diag.backtracks++;
			/* The child is only linked to its parent after a successful parse. */
			arr_reset(&prs->nodes, nodes_cnt);
			*off = cur;
			return 1;
		}

		*first = child;
		return 0;
	}
	case STX_TERM_TOK: {
		prs->diag.term_tok_calls++;
		const tok_type_t tok_type = term->val.tok;
		const uint mask		  = tok_type_mask(tok_type);

		char buf[32] = {0};

		size_t len = tok_type_print(mask, DST_BUF(buf));

		tok_t tok = lex_get_tok(prs->lex, *off);

		if (tok.type & mask) {
			if (prs_node_tok(prs, (tok_t){.type = tok_type, .start = tok.start, .len = tok.len}, first)) {
				err->node_failed = 1;
				return 1;
			}

			log_trace("cparse.prs", "%.*s: success +%d", (int)len, buf, tok.len);
			*off += tok.len;
			return 0;
		}

		if (!err->failed || *off >= err->tok) {
			err->rule   = rule;
			err->tok    = *off;
			err->exp    = term_id;
			err->failed = 1;
		}
		char act[32]   = {0};
		size_t act_len = lex_print_tok(prs->lex, tok, DST_BUF(act));
		log_trace("cparse.prs", "failed: expected %.*s, but got %.*s", (int)len, buf, act_len, act);
		return 1;
	}
	case STX_TERM_LIT: {
		prs->diag.term_lit_calls++;
		strv_t literal = stx_data_lit(prs->stx, term);

		for (uint i = 0; i < (uint)literal.len; i++) {
			tok_t tok = lex_get_tok(prs->lex, *off + i);

			if (tok.type & (1 << TOK_EOF)) {
				err->rule   = rule;
				err->tok    = *off + i;
				err->exp    = term_id;
				err->failed = 1;
				log_trace("cparse.prs", "\'%*s\': failed: end of toks", literal.len, literal.data);
				return 1;
			}

			strv_t c       = STRVN(&literal.data[i], 1);
			strv_t tok_val = lex_get_tok_val(prs->lex, tok);
			if (!strv_eq(tok_val, c)) {
				if (!err->failed || *off + i >= err->tok) {
					err->rule   = rule;
					err->tok    = *off + i;
					err->exp    = term_id;
					err->failed = 1;
				}

				char buf[256] = {0};
				size_t len    = strv_print(tok_val, DST_BUF(buf));

				log_trace("cparse.prs",
					  "failed: expected \'%*s\', but got \'%.*s\'",
					  literal.len,
					  literal.data,
					  (int)len,
					  buf);
				return 1;
			}
		}

		if (prs_node_lit(prs, *off, (uint)literal.len, first)) {
			err->node_failed = 1;
			return 1;
		}

		log_trace("cparse.prs", "\'%*s\': success +%d", literal.len, literal.data, literal.len);
		*off += (uint)literal.len;
		return 0;
	}
	case STX_TERM_OR: {
		prs->diag.term_or_calls++;
		if (!prs_parse_alternative(prs, rule, term->val.orv.l, off, first, err)) {
			log_trace("cparse.prs", "left: success");
			return 0;
		}

		if (err->node_failed) {
			return 1;
		}

		log_trace("cparse.prs", "left: failed");
		prs->diag.backtracks++;

		if (!prs_parse_alternative(prs, rule, term->val.orv.r, off, first, err)) {
			log_trace("cparse.prs", "right: success");
			return 0;
		}

		log_trace("cparse.prs", "right: failed");
		prs->diag.backtracks++;
		return 1;
	}
	default: log_warn("cparse.prs", "unknown term type: %d", term->type); break;
	}

	return 1;
}

static int prs_parse_terms(prs_t *prs, stx_node_t rule, stx_node_t terms, uint *off, prs_node_t *first, prs_parse_err_t *err)
{
	*first	 = (prs_node_t)-1;
	uint cur = *off;
	const stx_node_data_t *data;
	stx_node_foreach(&prs->stx->nodes, terms, data)
	{
		prs_node_t child = (prs_node_t)-1;
		if (prs_parse_term(prs, rule, terms, off, &child, err)) {
			*off = cur;
			return 1;
		}

		if (*first == (prs_node_t)-1) {
			*first = child;
		} else if (child != (prs_node_t)-1) {
			tree_app(&prs->nodes, *first, child);
		}
	}

	return 0;
}

static int prs_parse_rule(prs_t *prs, stx_node_t rule, uint *off, prs_node_t node, prs_parse_err_t *err)
{
	log_trace("cparse.prs", "<%d>", rule);
	prs->diag.rule_calls++;

	uint cur = *off;
	if (prs_cache_failed(prs, rule, cur)) {
		prs->diag.memo_hits++;
		return 1;
	}

	prs_node_t first;
	int failed = prs_parse_terms(prs, rule, rule, off, &first, err);
	if (first != (prs_node_t)-1) {
		prs_add_node(prs, node, first);
	}

	if (failed) {
		log_trace("cparse.prs", "<%d>: failed", rule);
		prs_cache_fail(prs, rule, cur);
		prs->diag.memo_stores++;
		*off = cur;
		return 1;
	}

	log_trace("cparse.prs", "<%d>: success +%d", rule, *off - cur);
	return 0;
}

int prs_parse(prs_t *prs, const lex_t *lex, const stx_t *stx, stx_node_t rule, prs_node_t *root, dst_t dst)
{
	if (prs == NULL || lex == NULL || stx == NULL) {
		return 1;
	}

	prs->lex = lex;
	prs->stx = stx;

	prs_reset(prs, 0);
	if (prs_cache_prepare(prs)) {
		return 1;
	}
	prs->diag = (prs_diag_t){
		.enabled     = 1,
		.next_report = 50000,
	};

	prs_parse_err_t err = {0};

	prs_node_t tmp;
	if (prs_node_rule(prs, rule, &tmp)) {
		return 1;
	}

	uint parsed = 0;
	prs_diag_report(prs, "starting root rule", rule, rule, parsed);
	if (prs_parse_rule(prs, rule, &parsed, tmp, &err) || parsed != prs->lex->src.len) {
		prs_diag_report(prs, "failed root rule", rule, rule, parsed);
		if (err.node_failed) {
			return 1;
		}

		if (!err.failed) {
			log_error("cparse.prs", "wrong syntax");
			return 1;
		}

		const stx_node_data_t *term = stx_get_node(prs->stx, err.exp);

		tok_loc_t loc = lex_get_tok_loc(prs->lex, err.tok);

		dst.off += lex_tok_loc_print_loc(prs->lex, loc, dst);

		if (term->type == STX_TERM_TOK) {
			char buf[32] = {0};
			size_t len   = tok_type_print(tok_type_mask(term->val.tok), DST_BUF(buf));
			dst.off += dputf(dst, "error: expected %.*s\n", (int)len, buf);

		} else {
			strv_t exp_str = stx_data_lit(prs->stx, term);
			dst.off += dputf(dst, "error: expected \'%.*s\'\n", exp_str.len, exp_str.data);
		}

		dst.off += lex_tok_loc_print_src(prs->lex, loc, dst);
		return 1;
	}
	prs_diag_report(prs, "completed root rule", rule, rule, parsed);

	if (root) {
		*root = tmp;
	}

	log_trace("cparse.prs", "success");
	return 0;
}

static size_t print_nodes(void *data, dst_t dst, const void *priv)
{
	const prs_t *prs = priv;

	size_t off = dst.off;

	const prs_node_data_t *node = data;
	switch (node->type) {
	case PRS_NODE_RULE: {
		stx_node_data_t *rule = stx_get_node(prs->stx, node->val.rule);
		strv_t name	      = strvbuf_get(&prs->stx->strs, rule->val.name);
		dst.off += dputf(dst, "%.*s\n", name.len, name.data);
		break;
	}
	case PRS_NODE_TOKEN: {
		char type[32]	= {0};
		size_t type_len = tok_type_print(tok_type_mask(node->val.tok.type), DST_BUF(type));
		char val[32]	= {0};
		size_t val_len	= strv_print(lex_get_tok_val(prs->lex, node->val.tok), DST_BUF(val));
		dst.off += dputf(dst, "%.*s(%.*s)\n", (int)type_len, type, (int)val_len, val);
		break;
	}
	case PRS_NODE_LITERAL: {
		char val[32]   = {0};
		size_t val_len = strv_print(lex_get_tok_val(prs->lex, node->val.literal), DST_BUF(val));
		dst.off += dputf(dst, "\'%.*s\'\n", (int)val_len, val);
		break;
	}
	default: break;
	}

	return dst.off - off;
}

size_t prs_print(const prs_t *prs, prs_node_t node, dst_t dst)
{
	if (prs == NULL) {
		return 0;
	}
	return tree_print(&prs->nodes, node, print_nodes, dst, prs);
}
