#include <vector>
#include <cmath>
#include <iostream>
#include <algorithm>

// Constantes Físicas
const double RAIO_TERRA = 6371000.0;
const double PI = 3.14159265359;
const double SIGMA = 5.67e-8; // Stefan-Boltzmann
const double SOLAR_CONSTANT = 1361.0; // W/m^2
const double CP_AR = 1004.0; // Calor específico ar

extern "C" {

    /*
     * Estrutura do Modelo Climático Global
     * Grid Latitude x Longitude
     */
    class GCM {
    public:
        int n_lat, n_lon;
        std::vector<double> temperatura; // Temperatura da superfície (K)
        std::vector<double> u_wind;      // Vento Zonal (Leste-Oeste)
        std::vector<double> v_wind;      // Vento Meridional (Norte-Sul)
        std::vector<double> albedo;      // Refletividade (0.0 - 1.0)
        
        double co2_ppm;
        double tempo_simulacao;

        GCM(int lat, int lon) : n_lat(lat), n_lon(lon), co2_ppm(400.0), tempo_simulacao(0.0) {
            int tamanho = n_lat * n_lon;
            temperatura.resize(tamanho, 288.0); // Inicializar com 15°C (288K)
            u_wind.resize(tamanho, 0.0);
            v_wind.resize(tamanho, 0.0);
            albedo.resize(tamanho, 0.3); // Albedo médio da Terra

            // Inicializar com gradiente de temperatura latitudinal simples
            for (int i = 0; i < n_lat; ++i) {
                double lat_rad = get_lat_rad(i);
                for (int j = 0; j < n_lon; ++j) {
                    int idx = i * n_lon + j;
                    // T mais quente no equador, mais fria nos polos
                    temperatura[idx] = 300.0 - 40.0 * std::sin(std::abs(lat_rad)); 
                    
                    // Albedo maior nos polos (gelo)
                    if (std::abs(lat_rad) > 1.0) albedo[idx] = 0.6;
                    else albedo[idx] = 0.3; // Oceano/Terra
                }
            }
        }

        double get_lat_rad(int i) {
            return (PI * (i - n_lat / 2.0)) / (n_lat / 2.0); // Aproximadamente -PI/2 a PI/2
        }

        void passo_tempo(double dt) {
            tempo_simulacao += dt;
            
            // Variáveis temporárias para o próximo passo
            std::vector<double> nova_temp = temperatura;
            std::vector<double> novo_u = u_wind;
            std::vector<double> novo_v = v_wind;

            // Fator de Efeito Estufa (Simplificado)
            // A emissividade efetiva diminui com mais CO2, prendendo mais calor.
            // epsilon = epsilon_base - f(CO2)
            double fator_estufa = 1.0 - (0.4 + 0.1 * std::log(co2_ppm / 280.0)); 
            // Onde 280 é pré-industrial. Se aumentar CO2, fator_estufa diminui emissão para espaço.

            for (int i = 1; i < n_lat - 1; ++i) {
                double lat = get_lat_rad(i);
                double cos_lat = std::cos(lat);
                double coriolis = 2.0 * 7.2921e-5 * std::sin(lat);

                for (int j = 0; j < n_lon; ++j) {
                    int idx = i * n_lon + j;
                    
                    // --- 1. Radiatividade (Energia) ---
                    // Entrada Solar (Média diurna simplificada)
                    // F_in = (S0 / 4) * (1 - albedo) * fator_latitude
                    double insolacao = (SOLAR_CONSTANT / 4.0) * (1.0 - albedo[idx]) * std::cos(lat);
                    if (insolacao < 0) insolacao = 0;

                    // Saída Infravermelha (Lei de Stefan-Boltzmann + Efeito Estufa)
                    // F_out = epsilon * sigma * T^4
                    double radiacao_out = fator_estufa * SIGMA * std::pow(temperatura[idx], 4);

                    // Balanço de Energia: dT/dt = (Fin - Fout) / C (Capacidade térmica da coluna atm/oceano)
                    // Capacidade térmica arbitrária para estabilidade da simulação visual
                    double capacidade_termica = 1.0e7; 
                    
                    double dT_dt_rad = (insolacao - radiacao_out) / capacidade_termica;
                    
                    // --- 2. Dinâmica (Advecção/Difusão Simplificada) ---
                    // Difusão de calor (transporte dos trópicos para os polos)
                    // Simular células de Hadley grosseiramente
                    double difusao = 0.0;
                    int idx_norte = ((i + 1) * n_lon + j);
                    int idx_sul = ((i - 1) * n_lon + j);
                    double k_difusao = 5.0e4; // Coeficiente de difusão térmica
                    
                    difusao = k_difusao * (temperatura[idx_norte] + temperatura[idx_sul] - 2.0 * temperatura[idx]);

                    // Aplica mudanças
                    nova_temp[idx] += (dT_dt_rad + difusao/capacidade_termica) * dt;

                    // Dinâmica de Vento Simplificada (Geostrófico + Fricção)
                    // Velocidade impulsionada por gradiente de temperatura (vento térmico)
                    double grad_T_y = (temperatura[idx_norte] - temperatura[idx_sul]);
                    double forcamento_vento = -10.0 * grad_T_y; // Vento flui do quente pro frio (simplificação grosseira)
                    
                    // Coriolis desvia vento
                    double du_dt = coriolis * v_wind[idx] + forcamento_vento - 0.0001 * u_wind[idx]; // Fricção
                    double dv_dt = -coriolis * u_wind[idx] - 0.0001 * v_wind[idx];

                    novo_u[idx] += du_dt * dt;
                    novo_v[idx] += dv_dt * dt;
                }
            }
            
            temperatura = nova_temp;
            u_wind = novo_u;
            v_wind = novo_v;
        }
    };

    // Variável global para manter o estado
    GCM* modelo = nullptr;

    void inicializar_modelo(int lat, int lon) {
        if (modelo) delete modelo;
        modelo = new GCM(lat, lon);
    }

    void passo_simulacao(double dt) {
        if (modelo) modelo->passo_tempo(dt);
    }

    void set_co2(double ppm) {
        if (modelo) modelo->co2_ppm = ppm;
    }

    // Getters para copiar dados para o Python
    void get_temperatura(double* buffer) {
        if (modelo) std::copy(modelo->temperatura.begin(), modelo->temperatura.end(), buffer);
    }
    
    void get_vento_u(double* buffer) {
        if (modelo) std::copy(modelo->u_wind.begin(), modelo->u_wind.end(), buffer);
    }

    void get_vento_v(double* buffer) {
        if (modelo) std::copy(modelo->v_wind.begin(), modelo->v_wind.end(), buffer);
    }
    
    double get_temp_media_global() {
        if (!modelo) return 0.0;
        double soma = 0;
        for(double t : modelo->temperatura) soma += t;
        return soma / modelo->temperatura.size();
    }
}
