#include "ebnf.h"

#include "t_parse_alloc.h"
#include "test.h"

TEST(ebnf_init_free)
{
	START;

	ebnf_t ebnf = {0};

	EXPECT_NULL(ebnf_init(NULL, ALLOC_STD));
	mem_oom(1);
	EXPECT_NULL(ebnf_init(&ebnf, ALLOC_STD));
	mem_oom(0);
	EXPECT_PTR(ebnf_init(&ebnf, ALLOC_STD), &ebnf);

	ebnf_free(&ebnf);
	ebnf_free(NULL);

	END;
}

TEST(ebnf_get_stx)
{
	START;

	ebnf_t ebnf = {0};
	ebnf_init(&ebnf, ALLOC_STD);

	EXPECT_NULL(ebnf_get_stx(NULL, ALLOC_STD, DST_NONE()));
	mem_oom(1);
	EXPECT_NULL(ebnf_get_stx(&ebnf, ALLOC_STD, DST_NONE()));
	mem_oom(0);
	EXPECT_NOT_NULL(ebnf_get_stx(&ebnf, ALLOC_STD, DST_NONE()));

	char buf[1024] = {0};
	EXPECT_EQ(stx_print(&ebnf.stx, DST_BUF(buf)), 851);
	EXPECT_STR(buf,
		   "<file> ::= <ebnf> EOF\n"
		   "<ebnf> ::= <rules>\n"
		   "<rules> ::= <rule> <rules> | <rule>\n"
		   "<rule> ::= <rname> <spaces> '=' <space> <alt> NL\n"
		   "<rname> ::= LOWER <rchars> | LOWER\n"
		   "<spaces> ::= <space> <spaces> | <space>\n"
		   "<space> ::= ' '\n"
		   "<alt> ::= <concat> <space> '|' <space> <alt> | <concat>\n"
		   "<rchars> ::= <rchar> <rchars> | <rchar>\n"
		   "<rchar> ::= LOWER | '_'\n"
		   "<concat> ::= <factor> <space> <concat> | <factor>\n"
		   "<factor> ::= <term> <opt> | <term> <rep> | <term> <opt-rep> | <term>\n"
		   "<term> ::= <literal> | <token> | <rname> | <group>\n"
		   "<opt> ::= '?'\n"
		   "<rep> ::= '+'\n"
		   "<opt-rep> ::= '*'\n"
		   "<literal> ::= \"'\" <tdouble> \"'\" | '\"' <tsingle> '\"'\n"
		   "<token> ::= UPPER <token> | UPPER\n"
		   "<group> ::= '(' <alt> ')'\n"
		   "<tdouble> ::= <cdouble> <tdouble> | <cdouble>\n"
		   "<tsingle> ::= <csingle> <tsingle> | <csingle>\n"
		   "<cdouble> ::= <char> | '\"'\n"
		   "<csingle> ::= <char> | \"'\"\n"
		   "<char> ::= ALPHA | DIGIT | SYMBOL | ' '\n");

	ebnf_free(&ebnf);

	END;
}

TEST(estx_from_ebnf)
{
	START;

	ebnf_t ebnf = {0};
	ebnf_init(&ebnf, ALLOC_STD);
	ebnf_get_stx(&ebnf, ALLOC_STD, DST_NONE());

	uint line   = __LINE__ + 1;
	strv_t sbnf = STRV("file    = ebnf EOF\n"
			   "ebnf    = rule+\n"
			   "rule    = rname spaces '= ' alt NL\n"
			   "rname   = LOWER (LOWER | '_')*\n"
			   "alt     = concat (' | ' concat)*\n"
			   "concat  = factor (' ' factor)*\n"
			   "factor  = term (opt | rep | opt_rep)?\n"
			   "opt     = '?'\n"
			   "rep     = '+'\n"
			   "opt_rep = '*'\n"
			   "term    = literal | token | rname | group\n"
			   "literal = \"'\" (char | '\"')+ \"'\" | '\"' (char | \"'\")+ '\"'\n"
			   "token   = UPPER+\n"
			   "group   = '(' alt ')'\n"
			   "char    = ALPHA | DIGIT | SYMBOL | ' '\n"
			   "spaces  = ' '+\n");

	lex_t lex = {0};
	lex_init(&lex, 0, 1, ALLOC_STD);
	lex_tokenize(&lex, sbnf, STRV(__FILE__), line);

	prs_t prs = {0};
	prs_init(&prs, 100, ALLOC_STD);

	prs_node_t prs_root;
	prs_parse(&prs, &lex, &ebnf.stx, ebnf.file, &prs_root, DST_NONE());

	estx_t new_stx = {0};
	estx_init(&new_stx, 10, ALLOC_STD);
	estx_node_t root;
	EXPECT_EQ(estx_from_ebnf(NULL, &prs, prs_root, &new_stx, &root), 1);
	EXPECT_EQ(estx_from_ebnf(&ebnf, &prs, prs_root, &new_stx, &root), 0);
	EXPECT_EQ(root, 0);

	char buf[2048] = {0};
	estx_print(&new_stx, DST_BUF(buf));
	EXPECT_STR(buf,
		   "file = ebnf EOF\n"
		   "ebnf = rule+\n"
		   "rule = rname spaces '= ' alt NL\n"
		   "rname = LOWER (LOWER | '_')*\n"
		   "spaces = ' '+\n"
		   "alt = concat (' | ' concat)*\n"
		   "concat = factor (' ' factor)*\n"
		   "factor = term (opt | rep | opt_rep)?\n"
		   "term = literal | token | rname | group\n"
		   "opt = '?'\n"
		   "rep = '+'\n"
		   "opt_rep = '*'\n"
		   "literal = \"'\" (char | '\"')+ \"'\" | '\"' (char | \"'\")+ '\"'\n"
		   "token = UPPER+\n"
		   "group = '(' alt ')'\n"
		   "char = ALPHA | DIGIT | SYMBOL | ' '\n");

	estx_print_tree(&new_stx, DST_BUF(buf));
	EXPECT_STR(buf,
		   "<file>\n"
		   "└─con\n"
		   "  ├─<ebnf>\n"
		   "  └─EOF\n"
		   "\n"
		   "<ebnf>\n"
		   "└─<rule>+\n"
		   "\n"
		   "<rule>\n"
		   "└─con\n"
		   "  ├─<rname>\n"
		   "  ├─<spaces>\n"
		   "  ├─'= '\n"
		   "  ├─<alt>\n"
		   "  └─NL\n"
		   "\n"
		   "<rname>\n"
		   "└─con\n"
		   "  ├─LOWER\n"
		   "  └─group*\n"
		   "    └─alt\n"
		   "      ├─LOWER\n"
		   "      └─'_'\n"
		   "\n"
		   "<spaces>\n"
		   "└─' '+\n"
		   "\n"
		   "<alt>\n"
		   "└─con\n"
		   "  ├─<concat>\n"
		   "  └─group*\n"
		   "    └─con\n"
		   "      ├─' | '\n"
		   "      └─<concat>\n"
		   "\n"
		   "<concat>\n"
		   "└─con\n"
		   "  ├─<factor>\n"
		   "  └─group*\n"
		   "    └─con\n"
		   "      ├─' '\n"
		   "      └─<factor>\n"
		   "\n"
		   "<factor>\n"
		   "└─con\n"
		   "  ├─<term>\n"
		   "  └─group?\n"
		   "    └─alt\n"
		   "      ├─<opt>\n"
		   "      ├─<rep>\n"
		   "      └─<opt_rep>\n"
		   "\n"
		   "<term>\n"
		   "└─alt\n"
		   "  ├─<literal>\n"
		   "  ├─<token>\n"
		   "  ├─<rname>\n"
		   "  └─<group>\n"
		   "\n"
		   "<opt>\n"
		   "└─'?'\n"
		   "\n"
		   "<rep>\n"
		   "└─'+'\n"
		   "\n"
		   "<opt_rep>\n"
		   "└─'*'\n"
		   "\n"
		   "<literal>\n"
		   "└─alt\n"
		   "  ├─con\n"
		   "  │ ├─\"'\"\n"
		   "  │ ├─group+\n"
		   "  │ │ └─alt\n"
		   "  │ │   ├─<char>\n"
		   "  │ │   └─'\"'\n"
		   "  │ └─\"'\"\n"
		   "  └─con\n"
		   "    ├─'\"'\n"
		   "    ├─group+\n"
		   "    │ └─alt\n"
		   "    │   ├─<char>\n"
		   "    │   └─\"'\"\n"
		   "    └─'\"'\n"
		   "\n"
		   "<token>\n"
		   "└─UPPER+\n"
		   "\n"
		   "<group>\n"
		   "└─con\n"
		   "  ├─'('\n"
		   "  ├─<alt>\n"
		   "  └─')'\n"
		   "\n"
		   "<char>\n"
		   "└─alt\n"
		   "  ├─ALPHA\n"
		   "  ├─DIGIT\n"
		   "  ├─SYMBOL\n"
		   "  └─' '\n");

	estx_free(&new_stx);
	lex_free(&lex);
	prs_free(&prs);
	ebnf_free(&ebnf);

	END;
}

static _Alignas(max_align_t) unsigned char bytes[1024 * 1024];

TEST(estx_from_ebnf_owns_text)
{
	START;

	parse_storage_t storage = {.data = bytes, .capacity = sizeof(bytes)};
	alloc_t alloc		= {.alloc = parse_alloc, .realloc = parse_realloc, .priv = &storage};
	char source[]		= "start = prefix DIGIT \"tail\"\nprefix = 'head'\n";
	ebnf_t ebnf		= {0};
	lex_t lex		= {0};
	prs_t prs		= {0};
	estx_t estx		= {0};
	EXPECT_NOT_NULL(ebnf_init(&ebnf, alloc));
	EXPECT_NOT_NULL(ebnf_get_stx(&ebnf, alloc, DST_NONE()));
	EXPECT_NOT_NULL(lex_init(&lex, 0, sizeof(source) - 1, alloc));
	EXPECT_EQ(lex_tokenize(&lex, STRV(source), STRV("grammar"), 0), 0);
	EXPECT_NOT_NULL(prs_init(&prs, 256, alloc));

	prs_node_t file = (prs_node_t)-1;
	EXPECT_EQ(prs_parse(&prs, &lex, &ebnf.stx, ebnf.file, &file, DST_NONE()), 0);
	EXPECT_NOT_NULL(estx_init(&estx, 16, alloc));
	EXPECT_EQ(estx_from_ebnf(&ebnf, &prs, file, &estx, NULL), 0);

	prs_free(&prs);
	lex_free(&lex);
	ebnf_free(&ebnf);
	mem_set(source, 'x', sizeof(source) - 1);

	char buf[64] = {0};
	estx_print(&estx, DST_BUF(buf));
	EXPECT_STR(buf, "start = prefix DIGIT 'tail'\nprefix = 'head'\n");

	estx_free(&estx);
	END;
}

TEST(estx_from_ebnf_growth_failure)
{
	START;

	parse_storage_t storage = {.data = bytes, .capacity = sizeof(bytes)};
	alloc_t alloc		= {.alloc = parse_alloc, .realloc = parse_realloc, .priv = &storage};
	strv_t source		= STRV("start = 'a'\nnext = ('b' | item) DIGIT\nitem = 'x'\n");

	ebnf_t ebnf = {0};
	lex_t lex   = {0};
	prs_t prs   = {0};
	prs_node_t file;
	EXPECT_NOT_NULL(ebnf_init(&ebnf, alloc));
	EXPECT_NOT_NULL(ebnf_get_stx(&ebnf, alloc, DST_NONE()));
	EXPECT_NOT_NULL(lex_init(&lex, 0, (uint)source.len, alloc));
	EXPECT_EQ(lex_tokenize(&lex, source, STRV("grammar"), 0), 0);
	EXPECT_NOT_NULL(prs_init(&prs, 256, alloc));
	EXPECT_EQ(prs_parse(&prs, &lex, &ebnf.stx, ebnf.file, &file, DST_NONE()), 0);

	estx_t estx = {0};
	estx_node_t start;
	EXPECT_NOT_NULL(estx_init(&estx, 2, alloc));
	EXPECT_EQ(estx_rule(&estx, STRV("start"), &start), 0);
	size_t used		= estx.strs.used;
	estx.strs.alloc.realloc = NULL;

	estx_node_t root = (estx_node_t)-1;
	EXPECT_EQ(estx_from_ebnf(&ebnf, &prs, file, &estx, &root), 1);
	EXPECT_EQ(root, (estx_node_t)-1);
	EXPECT_EQ(estx.nodes.cnt, 1u);
	EXPECT_EQ(estx.strs.used, used);
	EXPECT_NULL(list_get_next(&estx.nodes, start, NULL));

	estx.strs.alloc.realloc = parse_realloc;
	EXPECT_EQ(estx_from_ebnf(&ebnf, &prs, file, &estx, &root), 0);
	EXPECT_EQ(root, start);
	char buf[128] = {0};
	estx_print(&estx, DST_BUF(buf));
	EXPECT_STR(buf, source.data);

	uint required = estx.nodes.cnt;
	estx_free(&estx);

	/* Refuse each node in turn, including forward references and the enclosing group and sequences. */
	for (uint capacity = 1; capacity < required; capacity++) {
		EXPECT_NOT_NULL(estx_init(&estx, capacity, alloc));
		EXPECT_EQ(estx_rule(&estx, STRV("start"), &start), 0);
		estx.nodes.alloc.realloc = NULL;
		root			 = (estx_node_t)-1;
		EXPECT_EQ(estx_from_ebnf(&ebnf, &prs, file, &estx, &root), 1);
		EXPECT_EQ(root, (estx_node_t)-1);
		EXPECT_EQ(estx.nodes.cnt, 1u);
		EXPECT_EQ(estx.strs.used, used);
		EXPECT_NULL(list_get_next(&estx.nodes, start, NULL));
		estx_free(&estx);
	}
	prs_free(&prs);
	lex_free(&lex);
	ebnf_free(&ebnf);
	END;
}

TESTP(estx_from_ebnf_incomplete_rule, strv_t missing)
{
	START;

	parse_storage_t storage = {.data = bytes, .capacity = sizeof(bytes)};
	alloc_t alloc		= {.alloc = parse_alloc, .realloc = parse_realloc, .priv = &storage};
	ebnf_t ebnf		= {0};
	lex_t lex		= {0};
	prs_t prs		= {0};
	estx_t estx		= {0};
	strv_t source		= STRV("start = 'a'\n");
	EXPECT_NOT_NULL(ebnf_init(&ebnf, alloc));
	EXPECT_NOT_NULL(ebnf_get_stx(&ebnf, alloc, DST_NONE()));
	EXPECT_NOT_NULL(lex_init(&lex, 0, (uint)source.len, alloc));
	EXPECT_EQ(lex_tokenize(&lex, source, STRV("grammar"), 0), 0);
	EXPECT_NOT_NULL(prs_init(&prs, 64, alloc));

	prs_node_t file = (prs_node_t)-1;
	EXPECT_EQ(prs_parse(&prs, &lex, &ebnf.stx, ebnf.file, &file, DST_NONE()), 0);
	EXPECT_NOT_NULL(estx_init(&estx, 4, alloc));
	estx_node_t entry;
	EXPECT_EQ(estx_from_ebnf(&ebnf, &prs, file, &estx, &entry), 0);

	/* Drop one required child from the parsed production. */
	stx_node_t rule = (stx_node_t)-1;
	EXPECT_EQ(stx_find_rule(&ebnf.stx, missing, &rule), 0);
	prs_node_t child = (prs_node_t)-1, parent = 0;
	tree_foreach_all(&prs.nodes, parent)
	{
		if (prs_get_rule(&prs, parent, rule, &child) == 0) {
			break;
		}
	}
	EXPECT_EQ(prs_remove_node(&prs, child), 0);

	uint nodes	 = estx.nodes.cnt;
	size_t used	 = estx.strs.used;
	estx_node_t root = (estx_node_t)-1;
	EXPECT_EQ(estx_from_ebnf(&ebnf, &prs, file, &estx, &root), 1);
	EXPECT_EQ(root, (estx_node_t)-1);
	EXPECT_EQ(estx.nodes.cnt, nodes);
	EXPECT_EQ(estx.strs.used, used);
	char buf[32] = {0};
	estx_print(&estx, DST_BUF(buf));
	EXPECT_STR(buf, source.data);

	estx_free(&estx);
	prs_free(&prs);
	lex_free(&lex);
	ebnf_free(&ebnf);
	END;
}

STEST(ebnf)
{
	SSTART;

	RUN(ebnf_init_free);
	RUN(ebnf_get_stx);
	RUN(estx_from_ebnf);
	RUN(estx_from_ebnf_owns_text);
	RUNP(estx_from_ebnf_incomplete_rule, STRV("ebnf"));
	RUNP(estx_from_ebnf_incomplete_rule, STRV("rules"));
	RUNP(estx_from_ebnf_incomplete_rule, STRV("rname"));
	RUNP(estx_from_ebnf_incomplete_rule, STRV("term"));
	RUNP(estx_from_ebnf_incomplete_rule, STRV("literal"));
	RUNP(estx_from_ebnf_incomplete_rule, STRV("tdouble"));
	RUN(estx_from_ebnf_growth_failure);

	SEND;
}
