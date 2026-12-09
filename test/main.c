#include "log.h"
#include "mem.h"
#include "test.h"

int log_write(int level, const char *component, const char *file, const char *func, int line, const char *fmt, ...)
{
	(void)level;
	(void)component;
	(void)file;
	(void)func;
	(void)line;
	(void)fmt;
	return 0;
}

int log_set_quiet(int id, int quiet)
{
	(void)id;
	(void)quiet;
	return -1;
}

STEST(bnf);
STEST(cfg);
STEST(cfg_prs);
STEST(ebnf);
STEST(eprs);
STEST(estx);
STEST(lex);
STEST(make);
STEST(prs);
STEST(stx);
STEST(tok);

TEST(cparse)
{
	SSTART;
	RUN(bnf);
	RUN(cfg);
	RUN(cfg_prs);
	RUN(ebnf);
	RUN(eprs);
	RUN(estx);
	RUN(lex);
	RUN(make);
	RUN(prs);
	RUN(stx);
	RUN(tok);
	SEND;
}

int main(int argc, char **argv)
{
	c_print_init();

	if (t_init(argc, argv)) {
		return 0;
	}

	static char report[64 * 1024];
	dst_t output = t_set_dst(DST_BUF(report));
	t_run(test_cparse, 1);
	t_set_dst(output);
	dputf(output, "%s", report);

	int ret = t_finish();

	mem_print(DST_STD());

	if (mem_check()) {
		ret = 1;
	}

	return ret;
}
