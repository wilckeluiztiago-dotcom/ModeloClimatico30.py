// src/core/types.h
#pragma once
#include <vector>
#include <cmath>

struct GridCell {
    // Posição
    double lat, lon;
    
    // Variáveis Termodinâmicas
    double T_atm;           // Temperatura atmosférica (K)
    double T_superficie;    // Temperatura da superfície (K)
    double T_oceano;        // Temperatura oceano mistura (K)
    
    // Dinâmica (Ventos)
    double u;               // Vento zonal (m/s, +leste)
    double v;               // Vento meridional (m/s, +norte)
    
    // Hidrologia
    double q;               // Umidade específica (kg/kg)
    double precipitacao;    // Taxa de precipitação (mm/dia)
    double evaporacao;      // Taxa de evaporação (mm/dia)
    
    // Superfície
    double albedo;
    double frac_gelo;       // Fração de gelo marinho (0-1)
    double frac_nuvem;      // Fração de cobertura de nuvens (0-1)
    double tipo_superficie; // 0=oceano, 1=terra
    
    // Legado (compatibilidade)
    double temperatura;     // Alias para T_superficie
    double gelo_marinho;    // Alias para frac_gelo
    double cobertura_nuvens;// Alias para frac_nuvem
    double umidade;         // Alias para q
    double pressao;         // Pa (não usado atualmente)
};

struct GlobalState {
    int n_lat, n_lon;
    std::vector<GridCell> cells;
    double co2_ppm;
    double ch4_ppb;
    double tempo;           // Tempo em segundos
    double dias;            // Tempo em dias
};
