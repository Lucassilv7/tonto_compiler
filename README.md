# Analisador Léxico, Sintático e Semântico - TONTO (Textual Ontology Language)

Este projeto implementa as três fases de um compilador — **Analisador Léxico (Scanner)**, **Analisador Sintático (Parser)** e **Analisador Semântico** — para a linguagem declarativa de ontologias **TONTO**, desenvolvido para a disciplina de Compiladores da Universidade Federal Rural do Semi-Árido (UFERSA).

O compilador foi construído em **C++** integrando **Flex** (análise léxica), **Bison** (análise sintática), **Tabelas de Dispersão (`std::unordered_map`)** e um **Motor Semântico baseado em Grafo** para validação de Padrões de Projeto de Ontologias (*Ontology Design Patterns* — ODPs), gerenciado via **CMake**.

## Estrutura do Projeto

```text
tonto-compiler/
├── CMakeLists.txt     # Script de build integrando Bison, Flex e G++
├── casos.txt          # Dicionário de palavras fixas e estereótipos da linguagem
├── include/           # Arquivos de cabeçalho (.h)
│   ├── tabela.h
│   ├── semantico.h
│   └── tokens.h
├── src/               # Código-fonte principal (.cpp)
│   ├── parser.y       # Gramática livre de contexto e ações de povoamento (Bison)
│   ├── semantico.cpp
│   └── tabela.cpp     # Lógica de carregamento do dicionário
├── tests/             # Diretório contendo os arquivos .tonto para teste
├── build/             # Diretório gerado para os artefatos de compilação
└── tonto.l            # Regras léxicas e expressões regulares (Flex)
```

## Arquitetura de Dados (Tabela de Dispersão e Grafo em Memória)

Implementada em `include/tabela.h` e `src/tabela.cpp`, a memória do compilador opera em três camadas integradas:

1. **Tabela Léxica (`std::unordered_map<std::string, int>`):**
   * Carregada a partir de `casos.txt`, mapeando estereótipos, palavras reservadas e tipos nativos para os *tokens* do Bison em $O(1)$.
2. **Tabela Sintática (`std::unordered_map<std::string, Simbolo>`):**
   * Registra pacotes, imports, classes, *gensets* e relações com chave composta `escopo::nome` para evitar colisões entre pacotes.
3. **Grafo Semântico em Memória:**
   * `ClasseSemantica`: armazena nome, estereótipo, lista de classes-mãe (com suporte a **herança múltipla**, essencial para `roleMixin`) e vetor de `RelacaoInterna` (`@mediation`, `@characterization`, `@externalDependence`).
   * `GensetSemantico`: armazena nome, flags `is_disjoint` e `is_complete`, classe `general` e lista de `specifics`.
   * `RelacaoExterna`: armazena estereótipo (ex: `@material`), classe de origem, nome e classe de destino.

As funções de acesso retornam referências diretas (`&`), permitindo que o analisador semântico aplique **coerções** modificando as estruturas em memória.


# Tutorial de execução

### Instalação das dependências

Para compilar e executar o projeto, você precisará ter instalado em seu ambiente (Linux / WSL):

- GCC / G++ (Suporte a C++17)
- Flex (sudo apt-get install flex)
- CMake (sudo apt-get install cmake)
- Make (sudo apt-get install make)

### Baixar repositório do github
Abra o terminal a partir do diretorio em que deseja alocar o projeto e digite os seguintes comandos:
```bash
# Clonar repositorio na máquina local
git clone https://github.com/Lucassilv7/tonto_compiler.git

# Navegar para o diretório do projeto
cd CompTonto

# Abrir o VS Code
code 
```

### Build

Para gerar o executável do projeto, certifique-se de que está no diretório raiz do projeto e siga os seguintes passos no terminal

```bash
# 1. Acesse a pasta build (crie-a caso não exista):
mkdir -p build && cd build

# 2. Gere os arquivos de configuração do CMake:
cmake ..

# 3. Compile o projeto:
make 
```

### Execução
Para executar o projeto, siga os seguintes comandos no terminal:

```bash
# 1. Verifique em que diretório está (caso ainda esteja em build), execute o aquivo passando o conteudo de teste.tonto como argumaneto
./tonto ../tests/nome_do_arquivo.tonto

# 2. Caso tenha voltado para raiz `cd ..`, execute da seguinte forma ainda passando o conteudo de teste.tonto como argumento
build/tonto ../tests/nome_do_arquivo.tonto 
```
### Exemplo de Saída (Relatório Sintático + Semântico)

```text
=========================================
   RELATORIO DE ANALISE SEMANTICA (ODPs) 
=========================================

--- 1. PADROES COMPLETOS IDENTIFICADOS (2) ---
  [OK] [Phase Pattern] Genset 'AgePhase' sobre 'LivingPerson'.
  [OK] [Phase Pattern] Genset 'LifeStatus' sobre 'Person'.

--- 2. PADROES INCOMPLETOS / SOBRECARGA (1) ---
  [!]  [Relator Pattern] Relator 'CarRental' incompleto (falta relacao externa @material; ).

--- 3. TRATAMENTO DE ERROS (COERCOES APLICADAS: 1) ---
  [*]  [COERCAO] Relator 'CarRental' sem @material. Relacao @material derivada entre 'RentalCar' e 'Customer'.
=========================================
```