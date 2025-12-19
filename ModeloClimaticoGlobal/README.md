# Modelo Climático Global 3D

Um simulador de mudanças climáticas baseado em física (GCM simplificado) que demonstra os efeitos do aumento de CO2 na temperatura global.

## Autor
**Luiz Tiago Wilcke**

## Estrutura do Projeto
O projeto utiliza uma arquitetura híbrida para máxima performance e visualização rica:
- **Núcleo (C++):** Resolve equações de termodinâmica, balanço radiativo e dinâmica de fluidos atmosférica numa grade esférica.
- **Visualização (Python/PyQt5):** Renderiza os mapas de temperatura em tempo real e gráficos de evolução térmica.

## Física Implementada
1. **Grade Esférica:** Discretização da atmosfera em latitude/longitude.
2. **Ciclo Radiativo:**
   - Radiação Solar (Entrada) baseada na latitude.
   - Radiação Infravermelha (Saída) modulada pelo Efeito Estufa.
   - **Efeito Estufa:** O aumento de CO2 (PPM) reduz a emissividade da atmosfera, retendo calor.
3. **Dinâmica:** Difusão térmica latitudinal (transporte de calor do equador para os polos).

## Como Executar

### Pré-requisitos
- Compilador C++ (g++)
- Python 3 + Bibliotecas (`numpy`, `matplotlib`, `PyQt5`)

### Instruções
1. **Compile o Núcleo:**
   Execute o script de compilação na raiz do projeto:
   ```bash
   bash compilar.sh
   ```

2. **Execute a Interface:**
   ```bash
   python3 src/gcm_vis.py
   ```

## Controles
- **Slider CO2:** Aumente a concentração de CO2 para ver a temperatura global subir.
- **Cenários:** Botões rápidos para "Dobrar CO2" ou Resetar para níveis pré-industriais.
