#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>

typedef enum {
    TOK_WORD,  
    TOK_PIPE,  
    TOK_LT,
    TOK_GT, 
    TOK_DGT,
    TOK_AMP,
    TOK_SEMI,
    TOK_EOF  
} token_type_t;

typedef enum { Q_NONE, Q_SINGLE, Q_DOUBLE } quote_t;

typedef struct segment {
    char           *text;  
    quote_t         quote; 
    struct segment *next;
} segment_t;

typedef struct word {
    segment_t   *segments;
    int          quoted_or_escaped;  
    struct word *next;              
} word_t;

typedef struct {
    token_type_t type;
    size_t       position;  
    word_t      *word;   
} token_t;

typedef struct {
    size_t      position;
    const char *message; 
} parse_error_t;

int  lex_line(const char *line, token_t **tokens, size_t *count, parse_error_t *err);
void tokens_free(token_t *tokens, size_t count);
void tokens_dump(const token_t *tokens, size_t count);
void word_free(word_t *w);

#endif