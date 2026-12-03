%{
#include <iostream>
#include <string>
#include <vector>
#include "tabela.h"
#include "semantico.h"

using namespace std;

extern int yylex();
extern int linha;
extern int coluna;
extern char* yytext;
extern FILE* yyin;

void yyerror(const char* s);

// Variáveis de contexto durante o parsing
string pacote_atual = "global";
string classe_atual = "";
vector<string> lista_classes_temp;

// Variáveis temporárias para montagem de Gensets
bool gs_disjoint = false;
bool gs_complete = false;
string gs_general = "";
vector<string> gs_specifics;
%}

%define api.value.type {std::string}

%token ESTEREOTIPO_CLASSE ESTEREOTIPO_RELACAO PALAVRA_RESERVADA
%token TIPO_NATIVO META_ATRIBUTO TIPO_NOVO
%token CONV_CLASSE CONV_RELACAO CONV_INSTANCIA ERRO_LEXICO
%token CARDINALIDADE SETA

%start ontologia

%%

ontologia:
    /* vazio */
    | ontologia construto
    ;

construto:
    declaracao_pacote_ou_import
    | declaracao_classe
    | declaracao_genset
    | declaracao_relacao_externa
    | error { yyerrok; yyclearin; }
    ;

/* === 1. PACOTES E IMPORTS === */
declaracao_pacote_ou_import:
    PALAVRA_RESERVADA CONV_CLASSE {
        if ($1 == "package") {
            pacote_atual = $2;
            inserir_simbolo_sintatico($2, "PACOTE", "global");
        } else if ($1 == "import") {
            inserir_simbolo_sintatico($2, "IMPORT", "global");
        }
    }
    ;

/* === 2. CLASSES (Simples, Herança Múltipla e com Bloco Interno) === */
estereotipo_ou_tipo_classe:
    ESTEREOTIPO_CLASSE { $$ = $1; }
    | CONV_RELACAO     { $$ = $1; } /* Caso relator/mode/roleMixin venha como CONV_RELACAO */
    ;

declaracao_classe:
    /* Classe simples: kind Person */
    estereotipo_ou_tipo_classe CONV_CLASSE {
        inserir_simbolo_sintatico($2, "CLASSE (" + $1 + ")", pacote_atual);
        registrar_classe($2, $1, pacote_atual);
    }
    /* Classe com herança (1 ou mais pais): role Role1 specializes Class1, RoleMixin1 */
    | estereotipo_ou_tipo_classe CONV_CLASSE CONV_RELACAO { lista_classes_temp.clear(); } lista_classes {
        if ($3 == "specializes") {
            inserir_simbolo_sintatico($2, "CLASSE (" + $1 + ")", pacote_atual);
            registrar_classe($2, $1, pacote_atual, lista_classes_temp);
        }
    }
    /* Classe com bloco (ex: relator, mode, kind com atributos/relações) */
    | estereotipo_ou_tipo_classe CONV_CLASSE '{' {
        classe_atual = $2;
        inserir_simbolo_sintatico($2, "CLASSE (" + $1 + ")", pacote_atual);
        registrar_classe($2, $1, pacote_atual);
    } corpo_classe '}' {
        classe_atual = "";
    }
    ;

lista_classes:
    CONV_CLASSE { lista_classes_temp.push_back($1); }
    | lista_classes ',' CONV_CLASSE { lista_classes_temp.push_back($3); }
    ;

corpo_classe:
    /* vazio */
    | corpo_classe item_classe
    ;

/* Aceita @mediation tanto como token único quanto como '@' + palavra */
est_rel:
    ESTEREOTIPO_RELACAO        { $$ = $1; }
    | '@' ESTEREOTIPO_RELACAO  { $$ = $2; }
    | '@' CONV_RELACAO         { $$ = $2; }
    ;

card_opt:
    /* vazio */
    | CARDINALIDADE
    ;

item_classe:
    /* Relação interna com nome: @mediation -- involvesRental -- [1] RentalCar */
    est_rel card_opt SETA CONV_RELACAO SETA card_opt CONV_CLASSE {
        adicionar_relacao_interna(classe_atual, $1, $7);
    }
    /* Relação interna sem nome: @mediation [1..*] -- [1..*] Role_Name1 */
    | est_rel card_opt SETA card_opt CONV_CLASSE {
        adicionar_relacao_interna(classe_atual, $1, $5);
    }
    /* Relação interna sem seta: @mediation [1..*] [1..*] Role_Name1 */
    | est_rel CARDINALIDADE CARDINALIDADE CONV_CLASSE {
        adicionar_relacao_interna(classe_atual, $1, $4);
    }
    /* Outros elementos internos */
    | CONV_CLASSE | CONV_RELACAO | CONV_INSTANCIA
    | TIPO_NATIVO | META_ATRIBUTO | TIPO_NOVO | PALAVRA_RESERVADA
    | CARDINALIDADE | SETA | ',' | ':' | '@'
    | error { yyerrok; yyclearin; }
    ;

/* === 3. GENSETS (sem ação no início para evitar conflito no Bison) === */
declaracao_genset:
    cabecalho_genset CONV_CLASSE '{' corpo_genset '}' {
        inserir_simbolo_sintatico($2, "GENSET", pacote_atual);
        registrar_genset($2, gs_disjoint, gs_complete, gs_general, gs_specifics);
        gs_disjoint = false;
        gs_complete = false;
        gs_general = "";
        gs_specifics.clear();
    }
    ;

cabecalho_genset:
    PALAVRA_RESERVADA {
        gs_disjoint = false; gs_complete = false;
    }
    | PALAVRA_RESERVADA PALAVRA_RESERVADA {
        gs_disjoint = ($1 == "disjoint");
        gs_complete = ($1 == "complete");
    }
    | PALAVRA_RESERVADA PALAVRA_RESERVADA PALAVRA_RESERVADA {
        gs_disjoint = ($1 == "disjoint" || $2 == "disjoint");
        gs_complete = ($1 == "complete" || $2 == "complete");
    }
    ;

corpo_genset:
    /* vazio */
    | corpo_genset item_genset
    ;

item_genset:
    PALAVRA_RESERVADA CONV_CLASSE {
        if ($1 == "general") gs_general = $2;
    }
    | CONV_RELACAO CONV_CLASSE {
        if ($1 == "general") gs_general = $2;
    }
    | PALAVRA_RESERVADA { lista_classes_temp.clear(); } lista_classes {
        if ($1 == "specifics") gs_specifics = lista_classes_temp;
    }
    | CONV_RELACAO { lista_classes_temp.clear(); } lista_classes {
        if ($1 == "specifics") gs_specifics = lista_classes_temp;
    }
    ;

/* === 4. RELAÇÕES EXTERNAS (@material relation Role1 [1..*] -- nome -- [1..*] Role2) === */
kw_relation:
    PALAVRA_RESERVADA
    | CONV_RELACAO
    ;

seta_opt:
    /* vazio */
    | SETA
    ;

declaracao_relacao_externa:
    ESTEREOTIPO_RELACAO kw_relation CONV_CLASSE CARDINALIDADE seta_opt CONV_RELACAO seta_opt CARDINALIDADE CONV_CLASSE {
        inserir_simbolo_sintatico($6, "RELACAO EXTERNA", pacote_atual);
        registrar_relacao_externa($1, $3, $6, $9);
    }
    | ESTEREOTIPO_RELACAO kw_relation CONV_CLASSE CARDINALIDADE seta_opt CARDINALIDADE CONV_CLASSE {
        inserir_simbolo_sintatico($1, "RELACAO EXTERNA", pacote_atual);
        registrar_relacao_externa($1, $3, "", $7);
    }
    ;

%%

void yyerror(const char* s) {
    // Erros recuperados silenciosamente para não poluir o relatório semântico
}

int main(int argc, char** argv) {
    carregar_tabela("../casos.txt");

    if (argc > 1) {
        yyin = fopen(argv[1], "r");
        if (!yyin) {
            cerr << "Erro ao abrir o arquivo: " << argv[1] << endl;
            return 1;
        }
    }

    yyparse();
    imprimir_relatorio_sintatico();
    executar_analise_semantica();

    // No Passo 3 vamos chamar executar_analise_semantica() aqui!
    return 0;
}