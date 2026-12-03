#include "semantico.h"
#include "tabela.h"
#include <iostream>
#include <set>
#include <algorithm>

using namespace std;

static string norm_rel(const string& s){
    if (!s.empty() && s[0] == '@') return s.substr(1); // Remove '@' prefix
    return s;
}

// Busca recursivamente a classe-mãe (ou ancestral) do tipo 'kind'
static string buscar_kind_mae(const ClasseSemantica& cls,
                              const unordered_map<string, ClasseSemantica>& classes,
                              set<string>& visitados) {
    if (visitados.count(cls.nome)) return "";
    visitados.insert(cls.nome);

    for (const auto& pai : cls.pais) {
        auto it = classes.find(pai);
        if (it != classes.end()) {
            if (it->second.estereotipo == "kind") return pai;
            string ancestral = buscar_kind_mae(it->second, classes, visitados);
            if (!ancestral.empty()) return ancestral;
        }
    }
    return "";
}

static string buscar_kind_mae(const ClasseSemantica& cls,
                              const unordered_map<string, ClasseSemantica>& classes) {
    set<string> visitados;
    return buscar_kind_mae(cls, classes, visitados);
}

void executar_analise_semantica() {
    auto& classes = obeter_classes();
    auto& gensets = obter_gensets();
    auto& relacoes_ext = obter_relacoes_externas();

    vector<string> padroes_completos;
    vector<string> padroes_incompletos;
    vector<string> coercoes;

    // =========================================================================
    // 1. AUDITORIA DE CLASSES BASE (Subkind, Role, Phase) + COERÇÃO DE KIND
    // =========================================================================
    unordered_map<string, vector<string>> subkinds_por_kind;
    unordered_map<string, vector<string>> roles_por_kind;
    unordered_map<string, vector<string>> phases_por_kind;

    for (auto& [nome, cls] : classes) {
        if (cls.estereotipo == "subkind" || cls.estereotipo == "role" || cls.estereotipo == "phase") {
            string kind_mae = buscar_kind_mae(cls, classes);

            if (kind_mae.empty()) {
                // Coerção: cria/infere um Kind genérico para não quebrar a hierarquia
                string kind_inferido = "Kind_" + nome;
                coercoes.push_back(
                    "[COERCAO] Classe '" + nome + "' (" + cls.estereotipo +
                    ") nao possui classe-mae do tipo 'kind'. Inferido '" + kind_inferido + "'."
                );
                cls.pais.push_back(kind_inferido);
                kind_mae = kind_inferido;
            }

            if (cls.estereotipo == "subkind") subkinds_por_kind[kind_mae].push_back(nome);
            if (cls.estereotipo == "role")    roles_por_kind[kind_mae].push_back(nome);
            if (cls.estereotipo == "phase")   phases_por_kind[kind_mae].push_back(nome);
        }
    }

    // Regra específica de Phase: precisa de pelo menos uma irmã 'phase' sob o mesmo 'kind'
    for (const auto& [kind_mae, lista_phases] : phases_por_kind) {
        if (lista_phases.size() < 2) {
            padroes_incompletos.push_back(
                "[Phase Pattern] Incompleto para '" + kind_mae +
                "': a phase '" + lista_phases[0] + "' nao possui classe irma do tipo 'phase'."
            );
        }
    }

    // =========================================================================
    // 2. AUDITORIA DE GENSETS (Subkind, Role, Phase, RoleMixin) + COERÇÕES
    // =========================================================================
    for (auto& gs : gensets) {
        if (gs.specifis.empty()) continue;

        // Descobre o estereótipo predominante das subclasses
        string tipo_filhas = "";
        for (const auto& esp : gs.specifis) {
            if (classes.count(esp)) {
                tipo_filhas = classes[esp].estereotipo;
                break;
            }
        }

        string tipo_mae = classes.count(gs.general) ? classes[gs.general].estereotipo : "";

        // --- SUBKIND PATTERN ---
        if (tipo_filhas == "subkind") {
            if (!gs.is_disjoint) {
                gs.is_disjoint = true; // Coerção em memória
                coercoes.push_back(
                    "[COERCAO] Genset '" + gs.nome + "' de subkinds sem 'disjoint'. Restricao 'disjoint' aplicada."
                );
            }
            if (tipo_mae == "kind") {
                padroes_completos.push_back("[Subkind Pattern] Genset '" + gs.nome + "' sobre kind '" + gs.general + "'.");
            } else {
                padroes_incompletos.push_back("[Subkind Pattern] Genset '" + gs.nome + "' sem classe general do tipo 'kind'.");
            }
        }
        // --- ROLE PATTERN ---
        else if (tipo_filhas == "role" && tipo_mae == "kind") {
            if (gs.is_disjoint) {
                gs.is_disjoint = false; // Coerção em memória (disjoint não se aplica a roles)
                coercoes.push_back(
                    "[COERCAO] Genset '" + gs.nome + "' de roles declarou 'disjoint'. Restricao removida automaticamente."
                );
            }
            padroes_completos.push_back("[Role Pattern] Genset '" + gs.nome + "' sobre kind '" + gs.general + "'.");
        }
        // --- PHASE PATTERN ---
        else if (tipo_filhas == "phase") {
            if (!gs.is_disjoint) {
                gs.is_disjoint = true;
                coercoes.push_back(
                    "[COERCAO] Genset '" + gs.nome + "' de phases sem 'disjoint'. Restricao 'disjoint' aplicada."
                );
            }
            bool mae_valida = (tipo_mae == "kind") ||
                              (classes.count(gs.general) && !buscar_kind_mae(classes[gs.general], classes).empty());
            if (mae_valida && gs.specifis.size() >= 2) {
                padroes_completos.push_back("[Phase Pattern] Genset '" + gs.nome + "' sobre '" + gs.general + "'.");
            } else {
                padroes_incompletos.push_back(
                    "[Phase Pattern] Genset '" + gs.nome + "' incompleto (requer general com 'kind' e >= 2 phases)."
                );
            }
        }
        // --- ROLEMIXIN PATTERN ---
        else if (tipo_mae == "roleMixin") {
            set<string> kinds_distintos;
            for (const auto& role_nome : gs.specifis) {
                if (classes.count(role_nome) && classes[role_nome].estereotipo == "role") {
                    string k = buscar_kind_mae(classes[role_nome], classes);
                    if (!k.empty()) kinds_distintos.insert(k);
                }
            }

            if (kinds_distintos.size() >= 2) {
                padroes_completos.push_back(
                    "[RoleMixin Pattern] Genset '" + gs.nome + "' sobre roleMixin '" + gs.general +
                    "' integrando " + to_string(kinds_distintos.size()) + " kinds distintos."
                );
            } else {
                padroes_incompletos.push_back(
                    "[RoleMixin Pattern] RoleMixin '" + gs.general +
                    "' incompleto: requer roles que herdem de pelo menos 2 kinds diferentes."
                );
            }
        }
    }

    // =========================================================================
    // 3. RELATOR PATTERN (2+ @mediation + 1+ @material)
    // =========================================================================
    for (auto& [nome, cls] : classes) {
        if (cls.estereotipo != "relator") continue;

        vector<string> alvos_mediacao;
        for (const auto& rel : cls.relacoes_internas) {
            if (norm_rel(rel.esteriotipo) == "mediation") {
                alvos_mediacao.push_back(rel.destino);
            }
        }

        // Verifica se existe relação @material externa conectando os alvos mediados
        bool tem_material = false;
        for (const auto& ext : relacoes_ext) {
            if (norm_rel(ext.estereotipo) == "material") {
                bool orig_ok = find(alvos_mediacao.begin(), alvos_mediacao.end(), ext.origem) != alvos_mediacao.end();
                bool dest_ok = find(alvos_mediacao.begin(), alvos_mediacao.end(), ext.destino) != alvos_mediacao.end();
                if (orig_ok && dest_ok) {
                    tem_material = true;
                    break;
                }
            }
        }

        if (alvos_mediacao.size() >= 2 && tem_material) {
            padroes_completos.push_back("[Relator Pattern] Relator '" + nome + "' com mediacoes e relacao @material validas.");
        } else {
            string motivo = "";
            if (alvos_mediacao.size() < 2) motivo += "menos de 2 @mediation; ";
            if (!tem_material) {
                motivo += "falta relacao externa @material; ";
                if (alvos_mediacao.size() >= 2) {
                    // Coerção: deriva a relação @material entre os dois primeiros alvos
                    registrar_relacao_externa("@material", alvos_mediacao[0], "derivada_" + nome, alvos_mediacao[1]);
                    coercoes.push_back(
                        "[COERCAO] Relator '" + nome + "' sem @material. Relacao @material derivada entre '" +
                        alvos_mediacao[0] + "' e '" + alvos_mediacao[1] + "'."
                    );
                }
            }
            padroes_incompletos.push_back("[Relator Pattern] Relator '" + nome + "' incompleto (" + motivo + ").");
        }
    }

    // =========================================================================
    // 4. MODE PATTERN (@characterization + @externalDependence)
    // =========================================================================
    for (const auto& [nome, cls] : classes) {
        if (cls.estereotipo != "mode") continue;

        bool tem_char = false;
        bool tem_ext_dep = false;
        for (const auto& rel : cls.relacoes_internas) {
            string r = norm_rel(rel.esteriotipo);
            if (r == "characterization")   tem_char = true;
            if (r == "externalDependence") tem_ext_dep = true;
        }

        if (tem_char && tem_ext_dep) {
            padroes_completos.push_back("[Mode Pattern] Mode '" + nome + "' com @characterization e @externalDependence.");
        } else {
            string faltando = (!tem_char ? "@characterization " : "") + string(!tem_ext_dep ? "@externalDependence" : "");
            padroes_incompletos.push_back("[Mode Pattern] Mode '" + nome + "' incompleto (faltando: " + faltando + ").");
        }
    }

    // =========================================================================
    // 5. IMPRESSÃO DO RELATÓRIO SEMÂNTICO
    // =========================================================================
    cout << "\n=========================================\n";
    cout << "   RELATORIO DE ANALISE SEMANTICA (ODPs) \n";
    cout << "=========================================\n";

    cout << "\n--- 1. PADROES COMPLETOS IDENTIFICADOS (" << padroes_completos.size() << ") ---\n";
    if (padroes_completos.empty()) cout << "(Nenhum padrao completo identificado)\n";
    for (const auto& p : padroes_completos) cout << "  [OK] " << p << "\n";

    cout << "\n--- 2. PADROES INCOMPLETOS / SOBRECARGA (" << padroes_incompletos.size() << ") ---\n";
    if (padroes_incompletos.empty()) cout << "(Nenhum padrao incompleto detectado)\n";
    for (const auto& p : padroes_incompletos) cout << "  [!]  " << p << "\n";

    cout << "\n--- 3. TRATAMENTO DE ERROS (COERCOES APLICADAS: " << coercoes.size() << ") ---\n";
    if (coercoes.empty()) cout << "(Nenhuma coercao necessaria)\n";
    for (const auto& c : coercoes) cout << "  [*]  " << c << "\n";

    cout << "=========================================\n";
}