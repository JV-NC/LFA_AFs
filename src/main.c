#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "af.h"
#include "af_io.h"
#include "af_json.h"
#include "conversions.h"
#include "operations.h"
#include "simulator.h"

#ifdef _WIN32
#include <windows.h>
#undef MAX_PATH  /* windows.h também define MAX_PATH */
#endif

#define MAX_PATH 512
#define MAX_AFS  16

/* ── Banco de autômatos carregados ──────────────────────────────── */
static AF   *automata[MAX_AFS];
static char  af_names[MAX_AFS][64];
static int   af_count = 0;

/* Verifica se o caminho termina com a extensão dada */
static bool ends_with(const char *s, const char *suffix) {
    size_t slen = strlen(s), suflen = strlen(suffix);
    if (slen < suflen) return false;
    return strcmp(s + slen - suflen, suffix) == 0;
}

static int store_af(AF *af, const char *name) {
    if (af_count >= MAX_AFS) {
        fprintf(stderr, "[erro] Limite de %d autômatos atingido.\n", MAX_AFS);
        return -1;
    }
    automata[af_count] = af;
    snprintf(af_names[af_count], 64, "%s", name);
    printf("  → Armazenado como AF[%d] \"%s\"\n", af_count, name);
    return af_count++;
}

static void list_afs(void) {
    if (af_count == 0) {
        printf("  Nenhum autômato carregado.\n");
        return;
    }
    printf("\n  Autômatos carregados:\n");
    for (int i = 0; i < af_count; i++) {
        const char *type_str;
        switch (automata[i]->type) {
            case AF_TYPE_AFD:        type_str = "AFD"; break;
            case AF_TYPE_AFN:        type_str = "AFN"; break;
            case AF_TYPE_AFN_LAMBDA: type_str = "AFN-λ"; break;
            default:                 type_str = "?"; break;
        }
        printf("    [%d] %-20s (%s, %d estados)\n",
               i, af_names[i], type_str, automata[i]->num_states);
    }
}

static int select_af(const char *prompt) {
    list_afs();
    printf("  %s (índice): ", prompt);
    int idx;
    if (scanf("%d", &idx) != 1 || idx < 0 || idx >= af_count) {
        printf("  Índice inválido.\n");
        while (getchar() != '\n'); /* limpa buffer */
        return -1;
    }
    while (getchar() != '\n');
    return idx;
}

/* ── Menu principal ─────────────────────────────────────────────── */

static void print_menu(void) {
    printf("\n");
    printf("╔══════════════════════════════════════════════════════╗\n");
    printf("║     Simulador de Autômatos Finitos — LFA 2026       ║\n");
    printf("╠══════════════════════════════════════════════════════╣\n");
    printf("║  0. Carregar AF de arquivo                          ║\n");
    printf("║  1. Converter AFN multi-iniciais → AFN-λ            ║\n");
    printf("║  2. Converter AFN-λ → AFN                           ║\n");
    printf("║  3. Converter AFN → AFD                             ║\n");
    printf("║  4. Minimizar AFD                                   ║\n");
    printf("║  5. Testar palavras                                 ║\n");
    printf("║  6. União de AFDs                                   ║\n");
    printf("║  7. Interseção de AFDs                              ║\n");
    printf("║  8. Subtração de AFDs                               ║\n");
    printf("║  9. Complemento de AFD                              ║\n");
    printf("║ 10. Exportar AF para arquivo                        ║\n");
    printf("║ 11. Exibir AF                                       ║\n");
    printf("║ 12. Listar AFs carregados                           ║\n");
    printf("║ 99. Sair                                            ║\n");
    printf("╚══════════════════════════════════════════════════════╝\n");
    printf("Opção: ");
}

int main(void) {
#ifdef _WIN32
    /* Terminal do Windows em UTF-8 (acentos, bordas e λ do menu) */
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    int option;
    char path[MAX_PATH];
    char name[64];

    while (1) {
        print_menu();
        if (scanf("%d", &option) != 1) {
            while (getchar() != '\n');
            continue;
        }
        while (getchar() != '\n');

        switch (option) {

        /* ── 0: Carregar (.af ou .json) ────────────────────── */
        case 0: {
            printf("  Caminho do arquivo (.af ou .json): ");
            if (!fgets(path, MAX_PATH, stdin)) break;
            path[strcspn(path, "\n")] = '\0';

            if (ends_with(path, ".json")) {
                /* ── Formato JSON ── */
                char **json_names = NULL;
                int json_count = 0;
                AF **json_afs = af_load_json(path, &json_names, &json_count);
                if (!json_afs || json_count == 0) {
                    printf("  Nenhum autômato encontrado no JSON.\n");
                    break;
                }
                printf("  %d autômato(s) carregado(s) do JSON:\n", json_count);
                for (int i = 0; i < json_count; i++) {
                    store_af(json_afs[i], json_names[i]);
                    af_print(json_afs[i], stdout);
                    free(json_names[i]);
                }
                free(json_names);
                free(json_afs);
            } else {
                /* ── Formato .af ── */
                AF *af = af_load(path);
                if (!af) break;

                printf("  Nome para o autômato: ");
                if (!fgets(name, 64, stdin)) { af_free(af); break; }
                name[strcspn(name, "\n")] = '\0';

                store_af(af, name);
                af_print(af, stdout);
            }
            break;
        }

        /* ── 1: AFN multi → AFN-λ ──────────────────────────── */
        case 1: {
            int idx = select_af("Selecione o AFN");
            if (idx < 0) break;
            if (automata[idx]->initial_states->count <= 1) {
                printf("  AVISO: este autômato já possui apenas um estado inicial; nada a fazer.\n");
                break;
            }
            AF *result = afn_multi_to_afn_lambda(automata[idx]);
            if (!result) { printf("  Conversão falhou.\n"); break; }
            snprintf(name, 64, "%s→AFNλ", af_names[idx]);
            store_af(result, name);
            af_print(result, stdout);
            break;
        }

        /* ── 2: AFN-λ → AFN ───────────────────────────────── */
        case 2: {
            int idx = select_af("Selecione o AFN-λ");
            if (idx < 0) break;
            if (automata[idx]->type != AF_TYPE_AFN_LAMBDA) {
                printf("  AVISO: este autômato não tem transições λ; nada a remover.\n");
                break;
            }
            AF *result = afn_lambda_to_afn(automata[idx]);
            if (!result) { printf("  Conversão falhou.\n"); break; }
            snprintf(name, 64, "%s→AFN", af_names[idx]);
            store_af(result, name);
            af_print(result, stdout);
            break;
        }

        /* ── 3: AFN → AFD ─────────────────────────────────── */
        case 3: {
            int idx = select_af("Selecione o AFN");
            if (idx < 0) break;
            AF *result = afn_to_afd(automata[idx]);
            if (!result) { printf("  Conversão falhou.\n"); break; }
            snprintf(name, 64, "%s→AFD", af_names[idx]);
            store_af(result, name);
            af_print(result, stdout);
            break;
        }

        /* ── 4: Minimizar AFD ─────────────────────────────── */
        case 4: {
            int idx = select_af("Selecione o AFD");
            if (idx < 0) break;
            AF *result = afd_minimize(automata[idx]);
            if (!result) { printf("  ERRO: minimizar exige um AFD. Use \"3. Converter AFN → AFD\" antes.\n"); break; }
            snprintf(name, 64, "%s-min", af_names[idx]);
            store_af(result, name);
            af_print(result, stdout);
            break;
        }

        /* ── 5: Testar palavras ───────────────────────────── */
        case 5: {
            int idx = select_af("Selecione o AF");
            if (idx < 0) break;

            printf("  Modo: (1) Terminal  (2) Arquivo .txt\n  Escolha: ");
            int mode;
            if (scanf("%d", &mode) != 1) {
                while (getchar() != '\n') { /* limpa buffer */ }
                break;
            }
            while (getchar() != '\n') { /* limpa buffer */ }

            if (mode == 1) {
                simulate_from_terminal(automata[idx]);
            } else if (mode == 2) {
                printf("  Caminho do arquivo .txt: ");
                if (!fgets(path, MAX_PATH, stdin)) break;
                path[strcspn(path, "\n")] = '\0';
                simulate_from_file(automata[idx], path);
            }
            break;
        }

        /* ── 6: União ─────────────────────────────────────── */
        case 6: {
            int a = select_af("Selecione o 1º AFD");
            if (a < 0) break;
            int b = select_af("Selecione o 2º AFD");
            if (b < 0) break;
            AF *result = af_union(automata[a], automata[b]);
            if (!result) { printf("  ERRO: a operação exige dois AFDs. Use \"3. Converter AFN → AFD\" antes.\n"); break; }
            snprintf(name, 64, "%s∪%s", af_names[a], af_names[b]);
            store_af(result, name);
            af_print(result, stdout);
            break;
        }

        /* ── 7: Interseção ────────────────────────────────── */
        case 7: {
            int a = select_af("Selecione o 1º AFD");
            if (a < 0) break;
            int b = select_af("Selecione o 2º AFD");
            if (b < 0) break;
            AF *result = af_intersection(automata[a], automata[b]);
            if (!result) { printf("  ERRO: a operação exige dois AFDs. Use \"3. Converter AFN → AFD\" antes.\n"); break; }
            snprintf(name, 64, "%s∩%s", af_names[a], af_names[b]);
            store_af(result, name);
            af_print(result, stdout);
            break;
        }

        /* ── 8: Subtração ─────────────────────────────────── */
        case 8: {
            int a = select_af("Selecione o 1º AFD (A)");
            if (a < 0) break;
            int b = select_af("Selecione o 2º AFD (B)");
            if (b < 0) break;
            AF *result = af_subtraction(automata[a], automata[b]);
            if (!result) { printf("  ERRO: a operação exige dois AFDs. Use \"3. Converter AFN → AFD\" antes.\n"); break; }
            snprintf(name, 64, "%s-%s", af_names[a], af_names[b]);
            store_af(result, name);
            af_print(result, stdout);
            break;
        }

        /* ── 9: Complemento ───────────────────────────────── */
        case 9: {
            int idx = select_af("Selecione o AFD");
            if (idx < 0) break;
            AF *result = af_complement(automata[idx]);
            if (!result) { printf("  ERRO: o complemento exige um AFD. Use \"3. Converter AFN → AFD\" antes.\n"); break; }
            snprintf(name, 64, "compl(%s)", af_names[idx]);
            store_af(result, name);
            af_print(result, stdout);
            break;
        }

        /* ── 10: Exportar (.af ou .json) ─────────────────── */
        case 10: {
            int idx = select_af("Selecione o AF para exportar");
            if (idx < 0) break;
            printf("  Caminho de saída (.af ou .json): ");
            if (!fgets(path, MAX_PATH, stdin)) break;
            path[strcspn(path, "\n")] = '\0';

            int ret;
            if (ends_with(path, ".json")) {
                AF *arr[1] = { automata[idx] };
                const char *nms[1] = { af_names[idx] };
                ret = af_save_json(arr, nms, 1, path);
            } else {
                ret = af_save(automata[idx], path);
            }
            if (ret == 0) printf("  → Exportado para '%s'\n", path);
            break;
        }

        /* ── 11: Exibir ───────────────────────────────────── */
        case 11: {
            int idx = select_af("Selecione o AF");
            if (idx < 0) break;
            af_print(automata[idx], stdout);
            break;
        }

        /* ── 12: Listar ───────────────────────────────────── */
        case 12:
            list_afs();
            break;

        /* ── 99: Sair ─────────────────────────────────────── */
        case 99:
            printf("Encerrando...\n");
            for (int i = 0; i < af_count; i++) af_free(automata[i]);
            return 0;

        default:
            printf("  Opção inválida.\n");
            break;
        }
    }

    return 0;
}
