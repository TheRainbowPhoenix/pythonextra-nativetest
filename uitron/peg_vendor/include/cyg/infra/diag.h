#pragma once
extern "C" void peg_diag(const char *);
#define diag_printf(s, ...) peg_diag(s)
