#include "parser.h"

static int parse_program(void);
static int parse_prolog(void);
static int parse_function_list(void);
static int parse_function_definition(void);
static int parse_function_next(void);
static int parse_main_optional(void);
static int parse_parameters_optional(void);
static int parse_return_type_optional(void);
static int parse_body(void);
static int parse_parameter_type(void);
static int parse_parameter(void);
static int parse_parameter_next(void);
static int parse_block(void);
static int parse_expression(void);
static int parse_call(void);
static int parse_statement_list(void);
static int parse_statement(void);
static int parse_statement_next(void);
static int parse_variable_definition(void);
static int parse_variable_type(void);
static int parse_assigment(void);
static int parse_argument_list(void);
static int parse_argument(void);
static int parse_argument_next(void);
static int parse_return_from_function(void);
static int parse_if_statement(void);
static int parse_while_statement(void);


int parse(void) {
    return parse_program();
}

static int parse_program() {
    parse_prolog();
    parse_function_list();
    return 0;
}

static int parse_prolog() {
    //kontrola tokenů "import ifj26.*"
    return 0;
}

static int parse_function_list() {
    parse_function_definition();
    parse_function_next();
    return 0;
}

static int parse_function_definition() {
    parse_main_optional();
    //Check token "def"
    //Check token IDENTIFIER
    //Check token "("
    parse_parameters_optional();
    parse_return_type_optional();
    //Check token ")"
    //Check token "="
    parse_body();
    return 0;
}

static int parse_function_next() {
    parse_function_definition();
    //parse_function_next();
    //OR NOTHING
    return 0;
}

static int parse_main_optional() {
    //Check token "@main EOL | @main | ε"
    return 0;
}
static int parse_return_type_optional() {
    //Check token ":"
    parse_parameter_type();

    //OR ε
    return 0;
}

static int parse_parameters_optional() {
    parse_parameter();
    parse_parameter_next();
    return 0;
}
static int parse_parameter_next() {
    //Check token ","
    parse_parameter();
    //parse_parameter_next();

    //OR ε
    return 0;
}
static int parse_parameter() {
    //Check IDENTIFIER
    //Check token ":"
    parse_parameter_type();
    return 0;
}


static int parse_body() {
    //Check token "EOL"
    parse_block();

    //OR
    parse_expression();

    //OR
    parse_call();
    return 0;
}

static int parse_block() {
    parse_statement_list();
    return 0;
}

static int parse_statement_list() {
    parse_statement();
    parse_statement_next();
    return 0;
}

static int parse_statement_next() {
    //Check token "EOL"
    parse_statement();
    //parse_statement_next();

    //OR
    //Check token ";"
    parse_statement();
    //parse_statement_next();

    //OR -> ε
    return 0;
}

static int parse_statement() {
    //OR
    parse_variable_definition();
    //OR
    parse_assigment();
    //OR
    parse_call();
    //OR
    parse_return_from_function();
    //OR
    parse_if_statement();
    //OR
    parse_while_statement();
    //OR
    parse_expression();
    return 0;
}

static int parse_variable_definition() {
    //Check token "val|var"
    //Check token "IDENTIFIER"
    parse_variable_type();
    //Check token "="
    //Check token "("

    parse_expression();
    //OR
    parse_call();

    //Check token ")"
    return 0;
}

static int parse_variable_type() {
    //Check token ":"
    parse_parameter_type();

    //OR -> ε
    return 0;
}

static int parse_parameter_type() {
    //Int | Double | String | Unit
    return 0;
}

static int parse_assigment() {
    //Check token "IDENTIFIER"
    //Check token "="

    parse_expression();
    //OR
    parse_call();
    return 0;
}

static int parse_call() {
    //Check token "IDENTIFIER"
    //Check token "("
    parse_argument_list();
    //Check token ")"
    return 0;
}

static int parse_argument_list() {
    parse_argument();
    //parse_argument_next();
    return 0;
}

static int parse_argument_next() {
    //Check token ","
    parse_argument();
    parse_argument_next();

    //OR -> ε
    return 0;
}

static int parse_argument() {
    //IDENTIFIER | TERM | LITERAL
    return 0;
}


static int parse_return_from_function() {
    //Check token "return"
    parse_expression();
    //OR
    parse_call();
    //OR -> ε
    return 0;
}

static int parse_if_statement() {
    //Check token "if"
    parse_expression();
    //Check token "then"
    //Check token "EOL"
    parse_block();
    //Check token "else"
    //Check token "EOL"
    parse_block();
    return 0;
}

static int parse_while_statement() {
    //Check token "while"
    parse_expression();
    //Check token "do"¨
    //Check token "EOL"
    parse_block();
    return 0;
}

static int parse_expression() {
    //IDENTIFIER | LITERAL | TERM
    return 0;
}
