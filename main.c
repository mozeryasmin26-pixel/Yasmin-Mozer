#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h> // Biblioteca adicionada para a aleatoriedade do tempo

#define MAX_BAIRROS 300
#define MAX_POSTOS 50

typedef struct {
    int id;
    double lat;
    double lon;
    double tx_idosos;
    double tx_criancas;
    double tx_pobreza;
    double tx_populacao; 
    double peso_atual;
    int tipo_posto_atendimento; // 0 = Existente, 1 = Novo
    int id_posto_atendimento;   
} Bairro;

typedef struct {
    double lat;
    double lon;
} Infraestrutura;

int carregar_bairros(const char *nome_arquivo, Bairro mapa[]) {
    FILE *arquivo = fopen(nome_arquivo, "r");
    if (arquivo == NULL) {
        printf("Erro: Rode o gerador.exe primeiro!\n");
        return 0;
    }
    int i = 0;
    // Lendo os 7 parametros gerados
    while (fscanf(arquivo, "%d,%lf,%lf,%lf,%lf,%lf,%lf", 
                  &mapa[i].id, &mapa[i].lat, &mapa[i].lon, 
                  &mapa[i].tx_idosos, &mapa[i].tx_criancas, 
                  &mapa[i].tx_pobreza, &mapa[i].tx_populacao) == 7) {
        mapa[i].peso_atual = 1.0;
        i++;
    }
    fclose(arquivo);
    return i;
}

int carregar_existentes(const char *nome_arquivo, Infraestrutura existentes[]) {
    FILE *arquivo = fopen(nome_arquivo, "r");
    if (arquivo == NULL) return 0;
    int i = 0, id_lixo;
    while (fscanf(arquivo, "%d,%lf,%lf", &id_lixo, &existentes[i].lat, &existentes[i].lon) == 3) {
        i++;
    }
    fclose(arquivo);
    return i;
}

// EQUACAO DEFENSAVEL: Baseada no Indice de Vulnerabilidade em Saude
void calcular_pesos(Bairro mapa[], int total_bairros) {
    for (int i = 0; i < total_bairros; i++) {
        double peso_populacao = 0.35; // Demanda bruta (35%)
        double peso_pobreza   = 0.35; // Dependencia do SUS (35%)
        double peso_idosos    = 0.15; // Risco geriatrico (15%)
        double peso_criancas  = 0.15; // Risco pediatrico/mortalidade (15%)
        
        mapa[i].peso_atual = (mapa[i].tx_populacao * peso_populacao) + 
                             (mapa[i].tx_pobreza * peso_pobreza) + 
                             (mapa[i].tx_idosos * peso_idosos) +
                             (mapa[i].tx_criancas * peso_criancas);
        
        if (mapa[i].peso_atual <= 0.0) mapa[i].peso_atual = 0.01;
    }
}

double distancia(double lat1, double lon1, double lat2, double lon2) {
    return sqrt(pow(lat1 - lat2, 2) + pow(lon1 - lon2, 2));
}

void executar_kmeans_hibrido(Bairro mapa[], int total_bairros, 
                             Infraestrutura existentes[], int num_existentes,
                             Infraestrutura novos[], int num_novos) {
    
    // CORRECAO DA ARMADILHA DO MINIMO LOCAL: Chute inicial espalhado e aleatorio
    srand(time(NULL)); 
    for (int i = 0; i < num_novos; i++) {
        int bairro_sorteado = rand() % total_bairros;
        novos[i].lat = mapa[bairro_sorteado].lat;
        novos[i].lon = mapa[bairro_sorteado].lon;
    }

    int iteracoes = 0, mudou = 1;

    while (iteracoes < 100 && mudou) {
        mudou = 0;
        
        for (int i = 0; i < total_bairros; i++) {
            double menor_dist = -1;
            int tipo_posto = -1; 
            int id_posto = -1;

            // Busca os hospitais antigos
            for (int j = 0; j < num_existentes; j++) {
                double d = distancia(mapa[i].lat, mapa[i].lon, existentes[j].lat, existentes[j].lon);
                if (menor_dist == -1 || d < menor_dist) {
                    menor_dist = d; tipo_posto = 0; id_posto = j;
                }
            }

            // Busca as novas UBS
            for (int j = 0; j < num_novos; j++) {
                double d = distancia(mapa[i].lat, mapa[i].lon, novos[j].lat, novos[j].lon);
                if (menor_dist == -1 || d < menor_dist) {
                    menor_dist = d; tipo_posto = 1; id_posto = j;
                }
            }

            mapa[i].tipo_posto_atendimento = tipo_posto;
            mapa[i].id_posto_atendimento = id_posto;
        }

        for (int j = 0; j < num_novos; j++) {
            double soma_lat_peso = 0, soma_lon_peso = 0, soma_pesos = 0;
            
            for (int i = 0; i < total_bairros; i++) {
                if (mapa[i].tipo_posto_atendimento == 1 && mapa[i].id_posto_atendimento == j) {
                    soma_lat_peso += mapa[i].lat * mapa[i].peso_atual;
                    soma_lon_peso += mapa[i].lon * mapa[i].peso_atual;
                    soma_pesos += mapa[i].peso_atual;
                }
            }
            
            if (soma_pesos > 0) {
                double nova_lat = soma_lat_peso / soma_pesos;
                double nova_lon = soma_lon_peso / soma_pesos;
                
                if (nova_lat != novos[j].lat || nova_lon != novos[j].lon) {
                    novos[j].lat = nova_lat;
                    novos[j].lon = nova_lon;
                    mudou = 1;
                }
            }
        }
        iteracoes++;
    }
    printf("\n=> A Inteligencia Artificial estabilizou em %d iteracoes!\n", iteracoes);
}

void exportar_resultados(Bairro mapa[], int total_bairros, 
                         Infraestrutura existentes[], int num_existentes,
                         Infraestrutura novos[], int num_novos) {
    FILE *arquivo = fopen("saida_mapa.csv", "w");
    if (arquivo == NULL) return;
    
    fprintf(arquivo, "tipo,lat,lon,grupo\n");
    
    for (int i = 0; i < total_bairros; i++) {
        fprintf(arquivo, "1,%lf,%lf,%d\n", mapa[i].lat, mapa[i].lon, mapa[i].id_posto_atendimento);
    }
    for (int i = 0; i < num_existentes; i++) {
        fprintf(arquivo, "2,%lf,%lf,%d\n", existentes[i].lat, existentes[i].lon, i);
    }
    for (int i = 0; i < num_novos; i++) {
        fprintf(arquivo, "3,%lf,%lf,%d\n", novos[i].lat, novos[i].lon, i);
    }
    fclose(arquivo);
}

int main() {
    Bairro cidade[MAX_BAIRROS];
    int total_bairros = carregar_bairros("dados_simulados.csv", cidade);
    if (total_bairros == 0) return 1;

    Infraestrutura existentes[MAX_POSTOS];
    int total_existentes = carregar_existentes("hospitais_simulados.csv", existentes);
    
    printf("--- SISTEMA INTELIGENTE DE ALOCACAO DE UBS ---\n");
    printf("=> Bairros mapeados: %d\n", total_bairros);
    printf("=> Infraestrutura historica: %d unidades\n\n", total_existentes);
    
    int num_novos;
    printf("Quantas NOVAS UBS a prefeitura deseja construir? ");
    scanf("%d", &num_novos);
    
    if (num_novos <= 0 || num_novos > MAX_POSTOS) {
        printf("\nErro: Quantidade invalida.\n");
        return 1;
    }

    calcular_pesos(cidade, total_bairros);
    
    Infraestrutura novos_postos[num_novos]; 
    executar_kmeans_hibrido(cidade, total_bairros, existentes, total_existentes, novos_postos, num_novos);
    
    printf("\n--- COORDENADAS OTIMIZADAS PARA NOVAS CONSTRUCOES ---\n");
    for(int i = 0; i < num_novos; i++) {
        printf("NOVA UBS %d: Lat %.4f, Lon %.4f\n", i+1, novos_postos[i].lat, novos_postos[i].lon);
    }
    
    exportar_resultados(cidade, total_bairros, existentes, total_existentes, novos_postos, num_novos);
    printf("=> Arquivo 'saida_mapa.csv' gerado! Pronto para visualizacao.\n");
    
    return 0;
}
