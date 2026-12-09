#include "mem.h"
#include "test.h"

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

	t_runner_t runner;
	t_runner_config_t config = {.dst = DST_STD(), .wdst = WDST_STD()};
	int status		 = t_runner_init(&runner, config, argc, argv);
	if (status != 0) {
		return status < 0;
	}

	static char report[64 * 1024];
	dst_t output = t_set_dst(&runner, DST_BUF(report));
	t_run(&runner, test_cparse, 1);
	t_set_dst(&runner, output);
	dputf(output, "%s", report);

	int ret = t_finish(&runner);

	mem_print_stats(&runner.mem_stats, DST_STD());

	if (mem_check_stats(&runner.mem_stats)) {
		ret = 1;
	}

	t_runner_free(&runner);
	return ret;
}
