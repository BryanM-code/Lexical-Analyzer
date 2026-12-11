// Person 2: rules R11 - R19

#include "parser.h"
#include "lexer.h"

#include <iostream>
#include <cctype>
#include <iomanip>
#include <string>
#include <sstream>
#include <vector>

namespace {
    // private helper
    std::string lower(std::string s) {
        for(char &c : s) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char> (c)));
        }
        return s;
    }
    
    // read the next token from the lexer and print it (if the switch is on)
    void advance() {
        token = lexer(inputFile);
        if (printRules && token.type != "eof") {
            outputFile << "Token: " << std::left << std::setw(14) << token.type << "Lexeme: " << token.lexeme << "\n";
        }
    }
    // print a production rule (if the switch is on)
    void rule(const std::string &text) {
        if (printRules) {
            outputFile << "     " << text << "\n";
        }
    }
    // is the current token of this type? (e.g. "identifier")
    bool isType(const char * t) {
        return token.type == t;
    }
    // is the current token this operator or separator? (e.g. ";")
    bool isSym(const char * s) {
        return (token.type == "operator" || token.type == "separator") && token.lexeme == s;
    }
    // is the current token this keyword? (not case sensitive)
    bool isKw(const char * s) {
        return token.type == "keyword" && lower(token.lexeme) == s;
    }
    // can the current token start a declaration? (integer, boolean or real)
    bool isQualifier() {
        return isKw("integer") || isKw("boolean") || isKw("real");
    }
    // can the current token start a statement?
    bool isStatementStart() {
        return isSym("{") || isType("identifier") || isKw("if") || isKw("return") || isKw("put") || isKw("get") || isKw("while");
    }
    // line # of token
    int currentLine() {
        inputFile.clear();
        std::streampos pos = inputFile.tellg();
        if (pos < 0) {
            return 1;
        }
        int line = 1;
        char c;
        inputFile.seekg(0);
        while(inputFile.tellg() < pos && inputFile.get(c)) {
            if (c == '\n') {
                line++;
            }
        }
        inputFile.clear();
        inputFile.seekg(pos);
        return line;
    }
    // error message
    void fail(const std::string &expected) {
        std::ostringstream msg;
        msg << "Syntax error at line " << currentLine() << ": expected " << expected << " but found ";
        if (isType("eof")) {
            msg << "end of file";
        } else {
            msg << token.type << " '" << token.lexeme << "'";
        }
        outputFile << "\n" << msg.str() << "\n";
        outputFile.flush();
        std::cerr << msg.str() << "\n";
        std::exit(1);
    }
    // the current token must be this symbol: move past it, or report a syntax error
    void expectSym(const char * s, const std::string & context) {
        if (!isSym(s)) {
            fail("'" + std::string(s) + "'" + (context.empty() ? "" : " " + context));
        }
        advance();
    }
    // the current token must be this keyword: move past it, or report a syntax error
    void expectKw(const char * s) {
        if (!isKw(s)) {
            fail("keyword '" + std::string(s) + "'");
        }
        advance();
    }
    std::string expectIdentifier() {
        if (!isType("identifier")) {
            fail("an identifier");
        }
        std::string name = token.lexeme;
        advance();
        return name;
    }

    void semanticFail(const std::string &message) {
        std::ostringstream msg;
        msg << "Line " << currentLine() << ": " << message;
        outputFile << "\n" << msg.str() << std::endl;
        std::cerr << msg.str() << "\n";
        std::exit(1);
    }

    std::string declaredType;
    std::vector<int> ifJumps;
} // namespace


// R11. <Declaration List> ::= <Declaration> ; <Declaration List Prime>
void declarationList() {
    rule("<Declaration List> -> <Declaration> ; <Declaration List Prime>");
    declaration();
    expectSym(";", "after the declaration");
    declarationListPrime();
}

// R11. <Declaration List Prime> ::= <Declaration List> | <Empty>
void declarationListPrime() {
    if (isQualifier()) {
        rule("<Declaration List Prime> -> <Declaration List>");
        declarationList();
    } else {
        rule("<Declaration List Prime> -> \xCE\xB5"); // displays epsilon symbol
    }
}

// R12. <Declaration> ::= <Qualifier> <IDs>
void declaration() {
    rule("<Declaration> -> <Qualifier> <IDs>");
    declaredType = lower(token.lexeme);
    if (declaredType == "real") {
        semanticFail("Real type is not allowed in simplified Rat2");
    }
    qualifier();
    ids();
}

// R13. <IDs> ::= <Identifier> <IDs Prime>
void ids() {
    rule("<IDs -> <Identifier> <IDs Prime>");
    std::string name = expectIdentifier();
    if(!insert_symbol(name, declaredType)) {
        semanticFail("Identifier '" + name + "' is already declared");
    }
    idsPrime();
}

// R13. <IDs Prime> ::= , <IDs> | <Empty>
void idsPrime() {
    if (isSym(",")) {
        rule("<IDs Prime> -> , <IDs>");
        advance();
        ids();
    } else {
        rule("<IDs Prime> -> \xCE\xB5");
    }
}

// R14. <Statement List> ::= <Statement> <Statement List Prime>
void statementList() {
    rule("<Statement List> -> <Statement> <Statement List Prime>");
    statement();
    statementListPrime();
}

// R14. <Statement List Prime> ::= <Statement List> | <Empty>
void statementListPrime() {
    if(isStatementStart()) {
        rule("<Statement List Prime> -> <Statement List>");
        statementList();
    } else {
        rule("<Statement List Prime> -> \xCE\xB5");
    }
}

// R15. <Statement> ::= <Compound> | <Assign> | <If> | <Return> | <Print> | <Scan> | <While>
void statement() {
    if (isSym("{")) {
        rule("<Statement> -> <Compound>");
        compound();
    } else if(isType("identifier")) {
        rule("<Statement> -> <Assign>");
        assign();
    } else if (isKw("if")) {
        rule("<Statement> -> <If>");
        ifStatement();
    } else if(isKw("return")) {
        rule("<Statement> -> <Return>");
        returnStatement();
    } else if (isKw("put")) {
        rule("<Statement> -> <Print>");
        print();
    } else if (isKw("get")) {
        rule("<Statement> -> <Scan>");
        scan();
    } else if (isKw("while")) {
        rule("<Statement> -> <While>");
        whileStatement();
    } else {
        fail("a statement");
    }
}

// R16. <Compound> ::= { <Statement List> }
void compound() {
    rule("<Compound> -> { <Statement List> }");
    expectSym("{", "");
    statementList();
    expectSym("}", "to close the compound statement");
}

// R17. <Assign> ::= <Identifier> = <Expression> ;
void assign() {
    rule("<Assign> -> <Identifier> = <Expression> ;");
    std::string name = expectIdentifier();
    std::string type;
    int address = get_address(name, type);
    if(address < 0) {
        semanticFail("Undeclared identifier '" + name + "'");
    }
    expectSym("=", "after the identifier in an asignment");
    expression();
    if(expressionType != type) {
        semanticFail("Cannot assign " + expressionType + " to " + type + " identifier '" + name + "'");
    }
    gen_instr("POPM", std::to_string(address));
    expectSym(";", "at the end of assignment");
}

// R18. <If> ::= if ( <Condition> ) <Statement> <If Prime>
void ifStatement() {
    rule("<If> -> if ( <Condition> ) <Statement> <If Prime>");
    expectKw("if");
    expectSym("(", "after 'if'");
    condition();
    expectSym(")", "after the condition");
    ifJumps.push_back(conditionJump);
    statement();
    ifPrime();
}

// R18. <If Prime> ::= fi | else <Statement> fi
void ifPrime() {
    if(isKw("fi")) {
        rule("<If Prime> -> fi");
        back_patch(ifJumps.back(), instr_address);
        ifJumps.pop_back();
        gen_instr("LABEL");
        advance();
    } else if (isKw("else")) {
        rule("<If Prime> -> else <Statement> fi");
        advance();
        int jumpOverElse = gen_instr("JUMP");
        back_patch(ifJumps.back(), instr_address);
        ifJumps.pop_back();
        gen_instr("LABEL");
        statement();
        expectKw("fi");
        back_patch(jumpOverElse, instr_address);
        gen_instr("LABEL");
    } else {
        fail("'fi' or 'else'");
    }
}

// R19. <Return> ::= return <Return Prime>
void returnStatement() {
    rule("<Return> -> return <Return Prime>");
    semanticFail("'return' is not allowed in simplified Rat26F");
}
