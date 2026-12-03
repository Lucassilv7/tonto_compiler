#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include "parser.tab.hpp"

#define CONSULTA 0

using std::string;
using std::vector;
using std::unordered_map;

// Camada Léxica
void carregar_tabela(const string& caminho_casos);
void inserir(int tipo, const string& palavra);
int buscar(const string& palavra);

// Camada Sintática
struct Simbolo
{
    string nome;
    string categoria; // "PACOTE", "CLASSE", "RELACAO", "ENUM", "GENSET"
    string escopo;
};

void inserir_simbolo_sintatico(const string& nome, const string& categoria, const string& escopo);
void imprimir_relatorio_sintatico();

// Camada Semântica
struct RelacaoInterna
{
    string esteriotipo;
    string destino;
};

struct ClasseSemantica
{
    string nome;
    string estereotipo; // ex: "kind", "subkind", "role", "phase", "category", "mixin"
    string escopo;
    vector<string> pais; // suporta herança múltipla (necessário para RoleMixin)
    vector<RelacaoInterna> relacoes_internas;
};

struct GensetSemantico
{
    string nome;
    bool is_disjoint = false; // Indica se a classe é disjunta (não pode ter instâncias em comum com outras classes)
    bool is_complete = false; // Indica se a classe é completa (todas as subclasses possíveis estão definidas)
    string general;           // classe mãe
    vector<string> specifis;  // classes filhas
};

struct RelacaoExterna
{
    string estereotipo;
    string origem;
    string nome;
    string destino;
};

// Funções chamadas pelo Bison (parser.y) para popular o grafo semântico
void registrar_classe(const string& nome, const string& estereotipo, const string& escopo, const vector<string>& pais = {});
void adicionar_relacao_interna(const string& nome_classe, const string& estereotipo, const string& destino);
void registrar_genset(const string& nome, bool is_disjoint, bool is_complete, const string& general, const vector<string>& specifis);
void registrar_relacao_externa(const string& estereotipo, const string& origem, const string& nome, const string& destino);

// Acesso às estruturas para o módulo semântico (retorna referência para permitir coerção)
    unordered_map<string, ClasseSemantica>& obeter_classes();
vector<GensetSemantico>& obter_gensets();
vector<RelacaoExterna>& obter_relacoes_externas();