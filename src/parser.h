#ifndef PARSER_H
#define PARSER_H

#include "token.h"

int parse(void);

// Prototypy funkcí scanneru (poskytne je scanner)
Token get_next_token(void);
Token peek_next_token(void);

#endif
