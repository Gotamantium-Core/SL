#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/*
Compile with:

gcc -std=c11 -Wall -Wextra -o lexer 01.c
./lexer program.gay
*/


#define MAX_LEXEME 4096

static const char *keywords[] = {
    "auto", "break", "case", "char", "const", "continue", "default",
    "do", "double", "else", "enum", "extern", "float", "for", "goto",
    "if", "int", "long", "register", "return", "short", "signed",
    "sizeof", "static", "struct", "switch", "typedef", "union",
    "unsigned", "void", "volatile", "while"
};

static int isKeyword(const char* word) {
    size_t count = sizeof(keywords) / sizeof(keywords[0]);

    for (size_t i = 0; i < count; i++) {
        if (strcmp(word, keywords[i]) == 0) {
            return 1;
        }
    }

    return 0;
}

static void emit(const char* type, const char* text, int line) {
    printf("%-18s %-30s line %d\n", type, text, line);
}

static void appendChar(char* buffer, size_t* length, int ch) {
    if (*length + 1 < MAX_LEXEME) {
        buffer[*length] = (char)ch;
        (*length)++;
        buffer[*length] = '\0';
    }
}

static int isTwoCharOperator(int a, int b) {
    return (a == '=' && b == '=') || (a == '!' && b == '=') ||
           (a == '<' && b == '=') || (a == '>' && b == '=') ||
           (a == '+' && b == '+') || (a == '-' && b == '-') ||
           (a == '+' && b == '=') || (a == '-' && b == '=') ||
           (a == '*' && b == '=') || (a == '/' && b == '=') ||
           (a == '%' && b == '=') || (a == '&' && b == '&') ||
           (a == '|' && b == '|') || (a == '-' && b == '>') ||
           (a == '<' && b == '<') || (a == '>' && b == '>');
}

static int isThreeCharOperator(int a, int b, int c) {
    return (a == '<' && b == '<' && c == '=') ||
           (a == '>' && b == '>' && c == '=');
}

static int isOperatorChar(int ch) {
    return strchr("+-*/%=<>!&|^~?:", ch) != NULL;
}

static int isSeparator(int ch) {
    return strchr("()[]{};,.", ch) != NULL;
}

static void scan(const char* source) {
    size_t i = 0;
    int line = 1;

    while (source[i] != '\0') {
        char token[MAX_LEXEME] = "";
        size_t length = 0;
        int ch = (unsigned char)source[i];

        // Ignore spaces, tabs and newlines
        if (isspace((unsigned char)source[i])) {
            if (source[i] == '\n')
                line++;

            i++;
            continue;
        }

        // Ignore single-line comments
        if (source[i] == '/' && source[i + 1] == '/') {
            i += 2;

            while (source[i] != '\0' && source[i] != '\n')
                i++;

            continue;
        }

        // Ignore block comments
        if (source[i] == '/' && source[i + 1] == '*') {
            int comment_line = line;
            i += 2;

            while (source[i] != '\0' &&
                   !(source[i] == '*' && source[i + 1] == '/')) {
                if (source[i] == '\n')
                    line++;

                i++;
            }

            if (source[i] == '\0') {
                fprintf(stderr,
                        "Unterminated comment starting on line %d\n",
                        comment_line);
                return;
            }

            i += 2;
            continue;
        }

        // Identifier or keyword
        if (isalpha((unsigned char)ch) || ch == '_') {
            int start_line = line;

            while (isalnum((unsigned char)source[i]) || source[i] == '_')
                appendChar(token, &length, source[i++]);

            emit(isKeyword(token) ? "KEYWORD" : "IDENTIFIER",
                 token, start_line);
            continue;
        }

        // Integer or floating-point value
        if (isdigit((unsigned char)ch) ||
            (source[i] == '.' &&
             isdigit((unsigned char)source[i + 1]))) {
            int start_line = line;
            int has_dot = 0;

            while (isdigit((unsigned char)source[i]))
                appendChar(token, &length, source[i++]);

            if (source[i] == '.') {
                has_dot = 1;
                appendChar(token, &length, source[i++]);

                while (isdigit((unsigned char)source[i]))
                    appendChar(token, &length, source[i++]);
            }

            if (source[i] == 'e' || source[i] == 'E') {
                has_dot = 1;
                appendChar(token, &length, source[i++]);

                if (source[i] == '+' || source[i] == '-')
                    appendChar(token, &length, source[i++]);

                if (!isdigit((unsigned char)source[i])) {
                    emit("INVALID_NUMBER", token, start_line);
                    continue;
                }

                while (isdigit((unsigned char)source[i]))
                    appendChar(token, &length, source[i++]);
            }

            if (source[i] == 'f' || source[i] == 'F' ||
                source[i] == 'l' || source[i] == 'L') {
                has_dot = 1;
                appendChar(token, &length, source[i++]);
            }

            emit(has_dot ? "FLOAT_LITERAL" : "INTEGER_LITERAL",
                 token, start_line);
            continue;
        }

        // String or character literal
        if (source[i] == '"' || source[i] == '\'') {
            int start_line = line;
            int quote = source[i++];
            int closed = 0;

            appendChar(token, &length, quote);

            while (source[i] != '\0') {
                ch = (unsigned char)source[i];
                appendChar(token, &length, ch);
                i++;

                if (ch == '\\' && source[i] != '\0') {
                    appendChar(token, &length, source[i]);

                    if (source[i] == '\n')
                        line++;

                    i++;
                } else if (ch == quote) {
                    closed = 1;
                    break;
                } else if (ch == '\n') {
                    line++;
                    break;
                }
            }

            if (!closed) {
                emit("INVALID_LITERAL", token, start_line);
            } else {
                emit(quote == '"' ? "STRING_LITERAL" : "CHAR_LITERAL",
                     token, start_line);
            }

            continue;
        }

        // Longest-match operators: three characters, then two, then one
        if (isOperatorChar(ch)) {
            int start_line = line;

            if (source[i + 1] != '\0' &&
                source[i + 2] != '\0' &&
                isThreeCharOperator(ch, source[i + 1], source[i + 2])) {
                appendChar(token, &length, source[i++]);
                appendChar(token, &length, source[i++]);
                appendChar(token, &length, source[i++]);
            } else if (isTwoCharOperator(ch, source[i + 1])) {
                appendChar(token, &length, source[i++]);
                appendChar(token, &length, source[i++]);
            } else {
                appendChar(token, &length, source[i++]);
            }

            emit("OPERATOR", token, start_line);
            continue;
        }

        // Parentheses, braces, brackets, commas and similar symbols
        if (isSeparator(ch)) {
            int start_line = line;

            appendChar(token, &length, source[i++]);
            emit("SEPARATOR", token, start_line);
            continue;
        }

        // Any character not covered by the rules above
        appendChar(token, &length, source[i++]);
        emit("UNKNOWN", token, line);
    }
}

int main(int argc, char** argv) {
    FILE* input = stdin;

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [source-file]\n", argv[0]);
        return 1;
    }

    if (argc == 2) {
        input = fopen(argv[1], "rb");

        if (input == NULL) {
            perror(argv[1]);
            return 1;
        }
    }

    size_t capacity = 4096;
    size_t length = 0;
    char* source = malloc(capacity);

    if (source == NULL) {
        fprintf(stderr, "Memory allocation failed\n");

        if (input != stdin)
            fclose(input);

        return 1;
    }

    int ch;

    while ((ch = fgetc(input)) != EOF) {
        if (length + 1 >= capacity) {
            capacity *= 2;
            char* expanded = realloc(source, capacity);

            if (expanded == NULL) {
                fprintf(stderr, "Memory allocation failed\n");
                free(source);

                if (input != stdin)
                    fclose(input);

                return 1;
            }

            source = expanded;
        }

        source[length++] = (char)ch;
    }

    source[length] = '\0';

    if (input != stdin)
        fclose(input);

    scan(source);
    free(source);

    return 0;
}
