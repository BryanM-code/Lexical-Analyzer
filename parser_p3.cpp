// Rat26F parser rules R20 through R28.
#include "parser.h"
#include "lexer.h"

#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>

std::string expressionType;
int conditionJump = 0;

static const std::map<std::string, std::string> comparisonOpcodes = {
    {"==", "EQU"}, {"!=", "NEQ"}, {">", "GRT"},
    {"<", "LES"}, {">=", "GEQ"}, {"<=", "LEQ"}
};

static void nextToken()
{
    token = lexer(inputFile);

    if (printRules && token.type != "eof") {
        outputFile << "Token: " << std::left << std::setw(14) << token.type
                   << "Lexeme: " << token.lexeme << "\n";
    }
}

static void printRule(const std::string& rule)
{
    if (printRules) {
        outputFile << "     " << rule << "\n";
    }
}

static std::string lowercaseLexeme()
{
    std::string lexeme = token.lexeme;

    for (char& ch : lexeme) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return lexeme;
}

[[noreturn]] static void reportError(const std::string& message)
{
    inputFile.clear();
    std::streampos position = inputFile.tellg();
    // Count lines up to the current token.
    inputFile.seekg(0);
    int line = 1;
    char ch;
    while (inputFile.tellg() < position && inputFile.get(ch)) {
        if (ch == '\n') {
            line++;
        }
    }
    outputFile << "\nLine " << line << ": " << message << std::endl;
    std::cerr << "Line " << line << ": " << message << '\n';
    std::exit(1);
}

static void syntaxError(const std::string& expected)
{
    std::string found = token.type == "eof" ? "end of file" : token.type + " '" + token.lexeme + "'";
    reportError("Syntax error: expected " + expected + " but found " + found);
}

static void match(const std::string& expected)
{
    if (lowercaseLexeme() == expected) {
        nextToken();
    } else {
        syntaxError("'" + expected + "'");
    }
}

void print()
{
    printRule("<Print> -> put ( <Expression> ) ;");
    match("put");
    match("(");
    expression();
    match(")");
    match(";");
    gen_instr("STDOUT", "");
}

void scan()
{
    printRule("<Scan> -> get ( <IDs> ) ;");
    match("get");
    match("(");
    while (true) {
        if (token.type != "identifier") {
            syntaxError("an identifier in get()");
        }
        std::string type;
        int address = get_address(token.lexeme, type);
        if (address < 0) {
            reportError("Undeclared identifier '" + token.lexeme + "' in get()");
        }
        gen_instr("STDIN", "");
        gen_instr("POPM", std::to_string(address));
        nextToken();
        if (token.lexeme != ",") {
            break;
        }
        match(",");
    }
    match(")");
    match(";");
}

void whileStatement()
{
    printRule("<While> -> while ( <Condition> ) <Statement>");
    match("while");
    match("(");
    int loopStart = gen_instr("LABEL", "");
    condition();
    // The loop body may contain another condition.
    int exitJump = conditionJump;
    match(")");
    statement();
    gen_instr("JUMP", std::to_string(loopStart));
    back_patch(exitJump, instr_address);
}

void condition()
{
    printRule("<Condition> -> <Expression> <Relop> <Expression>");
    expression();
    std::string leftType = expressionType;
    std::string op = token.lexeme;
    relop();
    expression();
    if (leftType != expressionType) {
        reportError("Both sides of '" + op + "' must have matching types");
    }
    gen_instr(comparisonOpcodes.at(op), "");
    conditionJump = gen_instr("JUMPZ", "");
}

void relop()
{
    std::string op = token.lexeme;

    if (comparisonOpcodes.count(op)) {
        printRule("<Relop> -> " + op);
        nextToken();
    } else {
        syntaxError("a relational operator (==, !=, >, <, <=, >=)");
    }
}

void expression()
{
    printRule("<Expression> -> <Term> <Expression Prime>");
    term();
    expressionPrime();
}

void expressionPrime()
{
    if (token.lexeme == "+" || token.lexeme == "-") {
        printRule("<Expression Prime> -> " + token.lexeme + " <Term> <Expression Prime>");
        std::string op = token.lexeme;
        if (expressionType != "integer") {
            reportError("Left operand of '" + op + "' must be an integer");
        }
        nextToken();
        term();
        if (expressionType != "integer") {
            reportError("Right operand of '" + op + "' must be an integer");
        }
        gen_instr(op == "+" ? "ADD" : "SUB", "");
        expressionPrime();
    } else {
        printRule("<Expression Prime> -> ε");
    }
}

void term()
{
    printRule("<Term> -> <Factor> <Term Prime>");
    factor();
    termPrime();
}

void termPrime()
{
    if (token.lexeme == "*" || token.lexeme == "/") {
        printRule("<Term Prime> -> " + token.lexeme + " <Factor> <Term Prime>");
        std::string op = token.lexeme;
        if (expressionType != "integer") {
            reportError("Left operand of '" + op + "' must be an integer");
        }
        nextToken();
        factor();
        if (expressionType != "integer") {
            reportError("Right operand of '" + op + "' must be an integer");
        }
        gen_instr(op == "*" ? "MUL" : "DIV", "");
        termPrime();
    } else {
        printRule("<Term Prime> -> ε");
    }
}

void factor()
{
    if (token.lexeme == "-") {
        printRule("<Factor> -> - <Primary>");
        nextToken();
        // Negate the value by subtracting it from zero.
        gen_instr("PUSHI", "0");
        primary();
        if (expressionType != "integer") {
            reportError("Unary minus requires an integer");
        }
        gen_instr("SUB", "");
    } else {
        printRule("<Factor> -> <Primary>");
        primary();
    }
}

void primary()
{
    if (token.type == "identifier") {
        printRule("<Primary> -> <Identifier>");
        std::string name = token.lexeme;
        nextToken();
        primaryPrime();
        int address = get_address(name, expressionType);
        if (address < 0) {
            reportError("Undeclared identifier '" + name + "'");
        }
        gen_instr("PUSHM", std::to_string(address));
    } else if (token.type == "integer") {
        printRule("<Primary> -> <Integer>");
        expressionType = "integer";
        gen_instr("PUSHI", token.lexeme);
        nextToken();
    } else if (token.lexeme == "(") {
        printRule("<Primary> -> ( <Expression> )");
        nextToken();
        expression();
        match(")");
    } else if (token.type == "real") {
        reportError("Real literals are not allowed in simplified Rat26F");
    } else if (lowercaseLexeme() == "true" || lowercaseLexeme() == "false") {
        std::string value = lowercaseLexeme();
        printRule("<Primary> -> " + value);
        expressionType = "boolean";
        gen_instr("PUSHI", value == "true" ? "1" : "0");
        nextToken();
    } else {
        syntaxError("an identifier, integer, '(', true or false");
    }
}

void primaryPrime()
{
    if (token.lexeme == "(") {
        reportError("Function calls are not allowed in simplified Rat26F");
    }
}
