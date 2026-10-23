#ifndef ERROR_H
#define ERROR_H

typedef enum {
    ERR_OK = 0,
    ERR_LEXICAL = 1,
    ERR_SYNTAX = 2,
    ERR_SEMANTIC = 3,
    ERR_INTERNAL = 99
} ErrorCode;

#endif