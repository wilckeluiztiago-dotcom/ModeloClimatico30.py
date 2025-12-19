#include "core/types.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <vector>

// ============================================================
// CONSTANTES FÍSICAS GLOBAIS
// ============================================================
const double PI = 3.14159265359;
const double SIGMA = 5.67e-8;        // Stefan-Boltzmann (W/m²K⁴)
const double S0 = 1361.0;            // Constante Solar (W/m²)
const double OMEGA = 7.2921e-5;      // Velocidade angular da Terra (rad/s)
const double R_TERRA = 6.371e6;      // Raio da Terra (m)
const double G_ACCEL = 9.81;         // Gravidade (m/s²)
const double RHO_AR = 1.225;         // Densidade do ar (kg/m³)
const double CP_AR = 1004.0;         // Calor específico ar (J/kg·K)
const double L_VAP = 2.5e6;          // Calor latente vaporização (J/kg)
const double RHO_AGUA = 1025.0;      // Densidade água do mar (kg/m³)
const double CP_AGUA = 4186.0;       // Calor específico água (J/kg·K)
const double H_MISTURA = 50.0;       // Profundidade camada mistura oceano (m)

// Capacidade térmica efetiva (atmosfera + oceano superficial)
const double C_TERRA = RHO_AR * CP_AR * 8000.0;  // Atmosfera (~8km escala altura)
const double C_OCEANO = RHO_AGUA * CP_AGUA * H_MISTURA;

// Structs definidas em core/types.h

// ============================================================
// INTERFACE BASE PARA MÓDULOS
// ============================================================
class PhysicsModule {
public:
    virtual void update(GlobalState& state, double dt) = 0;
    virtual ~PhysicsModule() {}
};

// ============================================================
// MÓDULO 1: INICIALIZAÇÃO DO GRID
// ============================================================
class GridSystem : public PhysicsModule {
public:
    void initialize(GlobalState& state, int n_lat, int n_lon) {
        state.n_lat = n_lat;
        state.n_lon = n_lon;
        state.cells.resize(n_lat * n_lon);
        state.co2_ppm = 400.0;
        state.ch4_ppb = 1800.0;
        state.tempo = 0.0;
        state.dias = 0.0;

        for (int i = 0; i < n_lat; ++i) {
            double lat = PI * ((double)i / (n_lat - 1) - 0.5);
            for (int j = 0; j < n_lon; ++j) {
                double lon = 2.0 * PI * ((double)j / n_lon - 0.5);
                GridCell& c = state.cells[i * n_lon + j];
                
                c.lat = lat;
                c.lon = lon;
                
                // Temperatura inicial com gradiente latitudinal realista
                double T_base = 288.0 - 35.0 * std::pow(std::sin(std::abs(lat)), 1.2);
                c.T_atm = T_base;
                c.T_superficie = T_base;
                c.T_oceano = T_base - 2.0;
                
                // Ventos iniciais (ventos alísios e westerlies)
                c.u = 5.0 * std::sin(2.0 * lat);
                c.v = 0.0;
                
                // Hidrologia
                c.q = 0.01 * std::exp(-std::abs(lat) / 0.5);
                c.precipitacao = 0.0;
                c.evaporacao = 0.0;
                
                // Superfície
                c.albedo = 0.30;
                c.frac_gelo = (std::abs(lat) > 1.1) ? 0.8 : 0.0;
                c.frac_nuvem = 0.3;
                c.tipo_superficie = (std::abs(lat) < 0.3 && std::sin(lon * 5) > 0.5) ? 1.0 : 0.0;
            }
        }
    }
    void update(GlobalState&, double) override {}
};

// ============================================================
// MÓDULO 2: RADIAÇÃO SOLAR (ONDA CURTA)
// Equação: Q_solar = (S0/4) * (1 - α) * cos(φ) * f(nuvens)
// ============================================================
class SolarRadiation : public PhysicsModule {
public:
    void update(GlobalState& state, double dt) override {
        for (auto& c : state.cells) {
            // Fator de nuvens (nuvens refletem parte da radiação)
            double f_nuvem = 1.0 - 0.4 * c.frac_nuvem;
            
            // Insolação média diária
            double cos_lat = std::max(0.0, std::cos(c.lat));
            double Q_in = (S0 / 4.0) * (1.0 - c.albedo) * cos_lat * f_nuvem;
            
            // Aquecimento da superfície
            double C_efetivo = (c.tipo_superficie > 0.5) ? C_TERRA : C_OCEANO;
            c.T_superficie += (Q_in / C_efetivo) * dt;
        }
    }
};

// ============================================================
// MÓDULO 3: RADIAÇÃO ONDA LONGA (INFRAVERMELHA)
// Equação: Q_IR = ε * σ * T⁴ (Lei de Stefan-Boltzmann)
// Efeito Estufa: τ = f(CO2, CH4, H2O)
// ============================================================
class LongwaveRadiation : public PhysicsModule {
public:
    void update(GlobalState& state, double dt) override {
        // Forçamento radiativo dos gases de efeito estufa
        // ΔF = 5.35 * ln(CO2/CO2_ref) para CO2
        double F_co2 = 5.35 * std::log(state.co2_ppm / 280.0);
        double F_ch4 = 0.036 * (std::sqrt(state.ch4_ppb) - std::sqrt(700.0));
        double F_total = F_co2 + F_ch4;
        
        // Emissividade efetiva (reduzida pelo efeito estufa)
        double epsilon_base = 0.6;
        double epsilon = epsilon_base - F_total / 100.0;
        epsilon = std::max(0.3, std::min(0.9, epsilon));

        for (auto& c : state.cells) {
            double T = std::max(150.0, c.T_superficie);
            
            // Emissão de onda longa para o espaço
            double Q_out = epsilon * SIGMA * std::pow(T, 4);
            
            // Feedback de vapor d'água (amplifica aquecimento)
            double f_vapor = 1.0 + 0.5 * c.q / 0.02;
            Q_out /= f_vapor;
            
            double C_efetivo = (c.tipo_superficie > 0.5) ? C_TERRA : C_OCEANO;
            c.T_superficie -= (Q_out / C_efetivo) * dt;
            c.T_superficie = std::max(150.0, c.T_superficie);
        }
    }
};

// ============================================================
// MÓDULO 4: DINÂMICA ATMOSFÉRICA (NAVIER-STOKES SIMPLIFICADO)
// Equações:
//   ∂u/∂t = fv - (1/ρ)(∂p/∂x) - friction
//   ∂v/∂t = -fu - (1/ρ)(∂p/∂y) - friction
// Onde f = 2Ω sin(φ) é o parâmetro de Coriolis
// ============================================================
class AtmosphereDynamics : public PhysicsModule {
public:
    void update(GlobalState& state, double dt) override {
        int w = state.n_lon;
        std::vector<double> new_u(state.cells.size());
        std::vector<double> new_v(state.cells.size());
        std::vector<double> new_T(state.cells.size());

        for (int i = 1; i < state.n_lat - 1; ++i) {
            for (int j = 0; j < w; ++j) {
                int idx = i * w + j;
                int n = (i + 1) * w + j;
                int s = (i - 1) * w + j;
                int e = i * w + ((j + 1) % w);
                int o = i * w + ((j - 1 + w) % w);
                
                GridCell& c = state.cells[idx];
                
                // Parâmetro de Coriolis
                double f = 2.0 * OMEGA * std::sin(c.lat);
                
                // Gradiente de pressão (proporcional ao gradiente de temperatura)
                // ∂p/∂x ∝ ∂T/∂x (aproximação térmica)
                double dT_dx = (state.cells[e].T_superficie - state.cells[o].T_superficie) / (2.0 * R_TERRA * std::cos(c.lat) * (2*PI/w));
                double dT_dy = (state.cells[n].T_superficie - state.cells[s].T_superficie) / (2.0 * R_TERRA * (PI/(state.n_lat-1)));
                
                // Forçamento do gradiente de pressão (vento térmico)
                double px = -500.0 * dT_dx;
                double py = -500.0 * dT_dy;
                
                // Fricção superficial
                double friction = 1.0e-5;
                
                // Equações de momento (Euler explícito)
                double du_dt = f * c.v + px - friction * c.u;
                double dv_dt = -f * c.u + py - friction * c.v;
                
                new_u[idx] = c.u + du_dt * dt;
                new_v[idx] = c.v + dv_dt * dt;
                
                // Limitar velocidades
                new_u[idx] = std::max(-50.0, std::min(50.0, new_u[idx]));
                new_v[idx] = std::max(-30.0, std::min(30.0, new_v[idx]));
                
                // ============================================
                // ADVECÇÃO DE CALOR
                // ∂T/∂t = -u(∂T/∂x) - v(∂T/∂y) + difusão
                // ============================================
                double advec_x = -c.u * dT_dx;
                double advec_y = -c.v * dT_dy;
                
                // Difusão térmica (Laplaciano)
                double laplacian = state.cells[n].T_superficie + state.cells[s].T_superficie +
                                   state.cells[e].T_superficie + state.cells[o].T_superficie -
                                   4.0 * c.T_superficie;
                double kappa = 1.0e-6;
                double difusao = kappa * laplacian;
                
                new_T[idx] = c.T_superficie + (advec_x + advec_y + difusao) * dt;
                new_T[idx] = std::max(150.0, std::min(350.0, new_T[idx]));
            }
        }
        
        // Atualizar estado
        for (int i = 1; i < state.n_lat - 1; ++i) {
            for (int j = 0; j < w; ++j) {
                int idx = i * w + j;
                state.cells[idx].u = new_u[idx];
                state.cells[idx].v = new_v[idx];
                state.cells[idx].T_superficie = new_T[idx];
            }
        }
    }
};

// ============================================================
// MÓDULO 5: CICLO HIDROLÓGICO
// Evaporação: E = f(T, vento, umidade)
// Precipitação: P = f(q, T)
// ============================================================
class Hydrology : public PhysicsModule {
public:
    void update(GlobalState& state, double dt) override {
        for (auto& c : state.cells) {
            // Pressão de saturação (Clausius-Clapeyron simplificado)
            double T_celsius = c.T_superficie - 273.15;
            double e_sat = 6.11 * std::exp(17.27 * T_celsius / (T_celsius + 237.3));
            double q_sat = 0.622 * e_sat / 1013.25;
            
            // Evaporação (maior sobre oceanos quentes)
            if (c.tipo_superficie < 0.5) { // Oceano
                double wind_factor = std::sqrt(c.u * c.u + c.v * c.v + 1.0);
                c.evaporacao = 0.001 * wind_factor * (q_sat - c.q);
                c.evaporacao = std::max(0.0, c.evaporacao);
            } else {
                c.evaporacao = 0.0003 * (q_sat - c.q);
            }
            
            // Atualizar umidade
            c.q += c.evaporacao * dt / 86400.0;
            
            // Precipitação (quando umidade excede saturação)
            if (c.q > 0.8 * q_sat) {
                c.precipitacao = (c.q - 0.8 * q_sat) * 1000.0;
                c.q = 0.8 * q_sat;
                
                // Liberação de calor latente
                c.T_atm += L_VAP * c.precipitacao / (CP_AR * 1000.0);
            } else {
                c.precipitacao = 0.0;
            }
            
            // Limitar umidade
            c.q = std::max(0.0, std::min(0.05, c.q));
        }
    }
};

// ============================================================
// MÓDULO 6: GELO MARINHO E FEEDBACK GELO-ALBEDO
// ============================================================
class SeaIce : public PhysicsModule {
public:
    void update(GlobalState& state, double dt) override {
        double taxa = dt / (86400.0 * 30.0);
        
        for (auto& c : state.cells) {
            if (c.tipo_superficie > 0.5) continue; // Ignora terra
            
            // Formação de gelo (T < -1.8°C para água salgada)
            if (c.T_oceano < 271.35) {
                c.frac_gelo = std::min(1.0, c.frac_gelo + 0.15 * taxa);
                // Libera calor latente de fusão
                c.T_oceano += 1.0 * taxa;
            }
            // Derretimento de gelo
            else if (c.T_oceano > 273.15 && c.frac_gelo > 0) {
                double melt_rate = 0.3 * (c.T_oceano - 273.15) / 5.0;
                c.frac_gelo = std::max(0.0, c.frac_gelo - melt_rate * taxa);
                // Absorve calor latente
                c.T_oceano -= 0.5 * melt_rate * taxa;
            }
            
            // Feedback gelo-albedo
            c.albedo = 0.06 + 0.74 * c.frac_gelo;
            if (c.frac_nuvem > 0.5) c.albedo += 0.1;
        }
    }
};

// ============================================================
// MÓDULO 7: CAMADA DE MISTURA OCEÂNICA
// ============================================================
class OceanMixedLayer : public PhysicsModule {
public:
    void update(GlobalState& state, double dt) override {
        for (auto& c : state.cells) {
            if (c.tipo_superficie > 0.5) continue;
            
            // Troca de calor superfície-oceano
            double delta_T = c.T_superficie - c.T_oceano;
            double taxa_troca = 1.0e-6;
            
            c.T_oceano += taxa_troca * delta_T * dt;
            c.T_superficie -= 0.1 * taxa_troca * delta_T * dt;
            
            c.T_oceano = std::max(271.0, std::min(305.0, c.T_oceano));
        }
    }
};

// ============================================================
// CONTROLADOR PRINCIPAL
// ============================================================
class GCMController {
    GridSystem grid;
    std::vector<PhysicsModule*> modules;
    GlobalState state;

public:
    GCMController(int lat, int lon) {
        grid.initialize(state, lat, lon);
        
        modules.push_back(new SolarRadiation());
        modules.push_back(new LongwaveRadiation());
        modules.push_back(new AtmosphereDynamics());
        modules.push_back(new Hydrology());
        modules.push_back(new SeaIce());
        modules.push_back(new OceanMixedLayer());
    }

    void step(double dt) {
        state.tempo += dt;
        state.dias = state.tempo / 86400.0;
        
        for (auto& m : modules) {
            m->update(state, dt);
        }
    }

    void set_co2(double ppm) { state.co2_ppm = std::max(100.0, std::min(2000.0, ppm)); }
    void set_ch4(double ppb) { state.ch4_ppb = std::max(500.0, std::min(5000.0, ppb)); }
    
    void reset() { grid.initialize(state, state.n_lat, state.n_lon); }
    GlobalState& get_state() { return state; }
};

// ============================================================
// INTERFACE C PARA PYTHON
// ============================================================
extern "C" {
    GCMController* gcm = nullptr;

    void gcm_init(int lat, int lon) {
        if (gcm) delete gcm;
        gcm = new GCMController(lat, lon);
    }
    
    void gcm_step(double dt) {
        if (gcm) gcm->step(dt);
    }
    
    void gcm_set_co2(double ppm) { if (gcm) gcm->set_co2(ppm); }
    void gcm_set_ch4(double ppb) { if (gcm) gcm->set_ch4(ppb); }
    void gcm_reset() { if (gcm) gcm->reset(); }

    void gcm_get_temp(double* buffer) {
        if (!gcm) return;
        auto& cells = gcm->get_state().cells;
        for (size_t i = 0; i < cells.size(); ++i) {
            double t = cells[i].T_superficie;
            buffer[i] = std::isnan(t) ? 288.0 : t;
        }
    }
    
    void gcm_get_wind_u(double* buffer) {
        if (!gcm) return;
        auto& cells = gcm->get_state().cells;
        for (size_t i = 0; i < cells.size(); ++i) buffer[i] = cells[i].u;
    }
    
    void gcm_get_wind_v(double* buffer) {
        if (!gcm) return;
        auto& cells = gcm->get_state().cells;
        for (size_t i = 0; i < cells.size(); ++i) buffer[i] = cells[i].v;
    }
    
    void gcm_get_ice(double* buffer) {
        if (!gcm) return;
        auto& cells = gcm->get_state().cells;
        for (size_t i = 0; i < cells.size(); ++i) buffer[i] = cells[i].frac_gelo;
    }
    
    double gcm_get_avg_temp() {
        if (!gcm) return 288.0;
        double sum = 0; int count = 0;
        for (auto& c : gcm->get_state().cells) {
            if (!std::isnan(c.T_superficie)) { sum += c.T_superficie; count++; }
        }
        return count > 0 ? sum / count : 288.0;
    }
    
    double gcm_get_dias() {
        return gcm ? gcm->get_state().dias : 0.0;
    }
}
