import sys
import ctypes
import numpy as np
import matplotlib
matplotlib.use('Qt5Agg')
from matplotlib.backends.backend_qt5agg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.figure import Figure
from mpl_toolkits.mplot3d import Axes3D
from matplotlib.colors import LightSource
from scipy.ndimage import zoom
from PyQt5.QtWidgets import (QApplication, QMainWindow, QVBoxLayout, QHBoxLayout, 
                             QWidget, QLabel, QSlider, QFrame, QPushButton, QGridLayout, 
                             QTabWidget, QLineEdit, QGroupBox, QFormLayout, QScrollArea)
from PyQt5.QtCore import Qt, QTimer
from PyQt5.QtGui import QFont, QDoubleValidator
import os

# --- Carregar Biblioteca C++ ---
lib_path = os.path.abspath(os.path.join(os.path.dirname(__file__), 'libgcm.so'))
gcm_lib = ctypes.CDLL(lib_path)

gcm_lib.gcm_init.argtypes = [ctypes.c_int, ctypes.c_int]
gcm_lib.gcm_step.argtypes = [ctypes.c_double]
gcm_lib.gcm_set_co2.argtypes = [ctypes.c_double]
gcm_lib.gcm_get_temp.argtypes = [ctypes.POINTER(ctypes.c_double)]
gcm_lib.gcm_get_avg_temp.restype = ctypes.c_double
gcm_lib.gcm_reset.argtypes = []

class VisualizadorClima(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("Modelo Climático Global 3D - Física Avançada | Autor: Luiz Tiago Wilcke")
        self.setGeometry(20, 20, 1700, 1000)
        self.setStyleSheet("background-color: #0a0a1a; color: #eaeaea;")

        # Parâmetros Físicos Editáveis
        self.params = {
            'S0': 1361.0,        # Constante Solar (W/m²)
            'sigma': 5.67e-8,    # Stefan-Boltzmann
            'co2_ppm': 400.0,
            'ch4_ppb': 1800.0,
            'albedo_gelo': 0.8,
            'albedo_oceano': 0.06,
            'omega': 7.2921e-5,  # Vel angular Terra
        }
        
        self.n_lat = 50
        self.n_lon = 100
        
        gcm_lib.gcm_init(self.n_lat, self.n_lon)
        gcm_lib.gcm_set_co2(ctypes.c_double(self.params['co2_ppm']))

        self.temp_buffer = np.zeros(self.n_lat * self.n_lon, dtype=np.float64)
        self.temp_ptr = self.temp_buffer.ctypes.data_as(ctypes.POINTER(ctypes.c_double))

        self.historico_temp = []
        self.contador_dias = 0
        self.temp_referencia = None
        self.rotacao_esfera = 0

        # Interface
        widget_central = QWidget()
        self.setCentralWidget(widget_central)
        layout_principal = QHBoxLayout(widget_central)

        # === PAINEL ESQUERDO ===
        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        scroll.setFixedWidth(380)
        scroll.setStyleSheet("background-color: #0f0f25; border: none;")
        
        painel_esquerdo = QWidget()
        layout_esquerdo = QVBoxLayout(painel_esquerdo)

        # Título
        titulo = QLabel("MODELO CLIMÁTICO GLOBAL\ncom Equações Diferenciais")
        titulo.setStyleSheet("font-size: 14px; font-weight: bold; color: #4488ff;")
        titulo.setAlignment(Qt.AlignCenter)
        layout_esquerdo.addWidget(titulo)

        # === SEÇÃO: EQUAÇÕES ===
        grupo_eq = QGroupBox("📐 EQUAÇÕES FÍSICAS")
        grupo_eq.setStyleSheet("QGroupBox { color: #88aaff; font-weight: bold; border: 1px solid #334; padding: 10px; margin-top: 10px; }")
        layout_eq = QVBoxLayout(grupo_eq)

        equacoes = [
            ("Balanço Energético:", "dT/dt = (Q_in - Q_out) / C"),
            ("Radiação Solar:", "Q_in = (S₀/4)(1-α)cos(φ)"),
            ("Stefan-Boltzmann:", "Q_out = εσT⁴"),
            ("Efeito Estufa:", "ε = f(CO₂, CH₄, H₂O)"),
            ("Forçamento CO₂:", "ΔF = 5.35·ln(CO₂/280)"),
            ("Coriolis:", "f = 2Ω sin(φ)"),
            ("Advecção:", "∂T/∂t = -u·∂T/∂x - v·∂T/∂y"),
            ("Clausius-Clapeyron:", "e_sat = 6.11·e^(17.27T/(T+237))"),
        ]
        
        for nome, eq in equacoes:
            lbl_nome = QLabel(nome)
            lbl_nome.setStyleSheet("color: #aaccff; font-size: 10px;")
            lbl_eq = QLabel(eq)
            lbl_eq.setStyleSheet("color: #ffdd88; font-family: monospace; font-size: 11px; padding-left: 10px;")
            layout_eq.addWidget(lbl_nome)
            layout_eq.addWidget(lbl_eq)

        layout_esquerdo.addWidget(grupo_eq)

        # === SEÇÃO: PARÂMETROS EDITÁVEIS ===
        grupo_params = QGroupBox("⚙️ PARÂMETROS (edite e calcule)")
        grupo_params.setStyleSheet("QGroupBox { color: #88ff88; font-weight: bold; border: 1px solid #343; padding: 10px; margin-top: 10px; }")
        form_params = QFormLayout(grupo_params)

        self.inputs = {}
        params_info = [
            ('S0', 'Constante Solar S₀ (W/m²)', 1361.0),
            ('co2_ppm', 'CO₂ (ppm)', 400.0),
            ('ch4_ppb', 'CH₄ (ppb)', 1800.0),
            ('albedo_gelo', 'Albedo Gelo', 0.8),
            ('albedo_oceano', 'Albedo Oceano', 0.06),
        ]

        for key, label, default in params_info:
            inp = QLineEdit(str(default))
            inp.setStyleSheet("background-color: #1a1a3a; color: white; padding: 4px; border: 1px solid #444;")
            inp.setValidator(QDoubleValidator())
            self.inputs[key] = inp
            form_params.addRow(QLabel(label), inp)

        btn_aplicar = QPushButton("⚡ APLICAR E RECALCULAR")
        btn_aplicar.setStyleSheet("background-color: #2266aa; color: white; padding: 8px; font-weight: bold;")
        btn_aplicar.clicked.connect(self.aplicar_parametros)
        form_params.addRow(btn_aplicar)

        layout_esquerdo.addWidget(grupo_params)

        # === SEÇÃO: CÁLCULOS EM TEMPO REAL ===
        grupo_calc = QGroupBox("🔢 CÁLCULOS INSTANTÂNEOS")
        grupo_calc.setStyleSheet("QGroupBox { color: #ffaa44; font-weight: bold; border: 1px solid #554; padding: 10px; margin-top: 10px; }")
        layout_calc = QVBoxLayout(grupo_calc)

        self.lbl_Q_in = QLabel("Q_in = --")
        self.lbl_Q_out = QLabel("Q_out = --")
        self.lbl_forcamento = QLabel("ΔF_CO2 = --")
        self.lbl_equil = QLabel("T_equilíbrio = --")
        self.lbl_delta = QLabel("ΔT (anomalia) = --")

        for lbl in [self.lbl_Q_in, self.lbl_Q_out, self.lbl_forcamento, self.lbl_equil, self.lbl_delta]:
            lbl.setStyleSheet("font-family: monospace; color: #ffcc66;")
            layout_calc.addWidget(lbl)

        layout_esquerdo.addWidget(grupo_calc)

        # === CONTROLES DE SIMULAÇÃO ===
        grupo_sim = QGroupBox("🎮 SIMULAÇÃO")
        grupo_sim.setStyleSheet("QGroupBox { color: #ff8888; font-weight: bold; border: 1px solid #544; padding: 10px; margin-top: 10px; }")
        layout_sim = QVBoxLayout(grupo_sim)

        self.lbl_dias = QLabel("Dias: 0")
        self.lbl_dias.setStyleSheet("font-size: 14px; font-weight: bold;")
        layout_sim.addWidget(self.lbl_dias)

        for texto, dias in [("⏩ +100 dias", 100), ("⏩⏩ +1000 dias", 1000), ("⏩⏩⏩ +10000 dias", 10000)]:
            btn = QPushButton(texto)
            btn.setStyleSheet("background-color: #2060a0; color: white; padding: 5px;")
            btn.clicked.connect(lambda _, d=dias: self.avancar_dias(d))
            layout_sim.addWidget(btn)

        btn_reset = QPushButton("🔄 Reiniciar")
        btn_reset.setStyleSheet("background-color: #606060; color: white;")
        btn_reset.clicked.connect(self.reiniciar_simulacao)
        layout_sim.addWidget(btn_reset)

        layout_esquerdo.addWidget(grupo_sim)

        # Resultados
        grupo_res = QGroupBox("📊 RESULTADOS")
        grupo_res.setStyleSheet("QGroupBox { color: #aaaaff; border: 1px solid #446; padding: 10px; }")
        layout_res = QVBoxLayout(grupo_res)

        self.lbl_temp = QLabel("T Média: --")
        self.lbl_temp_eq = QLabel("T Equador: --")
        self.lbl_temp_polo = QLabel("T Polo: --")
        for lbl in [self.lbl_temp, self.lbl_temp_eq, self.lbl_temp_polo]:
            lbl.setStyleSheet("font-family: monospace;")
            layout_res.addWidget(lbl)
        layout_esquerdo.addWidget(grupo_res)

        layout_esquerdo.addStretch()
        lbl_autor = QLabel("Autor: Luiz Tiago Wilcke")
        lbl_autor.setStyleSheet("color: #555; font-size: 9px;")
        layout_esquerdo.addWidget(lbl_autor)

        scroll.setWidget(painel_esquerdo)
        layout_principal.addWidget(scroll)

        # === PAINEL DIREITO (VISUALIZAÇÕES) ===
        tabs = QTabWidget()
        tabs.setStyleSheet("""
            QTabWidget::pane { border: 1px solid #333; background: #0a0a1a; }
            QTabBar::tab { background: #1a1a3a; color: #aaa; padding: 10px 20px; font-size: 12px; }
            QTabBar::tab:selected { background: #2a2a5a; color: white; }
        """)

        # Aba Esfera 3D
        widget_esfera = QWidget()
        layout_esfera = QVBoxLayout(widget_esfera)
        self.fig_esfera = Figure(figsize=(10, 9), facecolor='#050510')
        self.canvas_esfera = FigureCanvas(self.fig_esfera)
        self.ax_esfera = self.fig_esfera.add_subplot(111, projection='3d')
        layout_esfera.addWidget(self.canvas_esfera)
        tabs.addTab(widget_esfera, "🌍 Terra 3D")

        # Aba Mapas
        widget_mapas = QWidget()
        layout_mapas = QGridLayout(widget_mapas)
        
        self.fig_mapa = Figure(figsize=(8, 3.5), facecolor='#050510')
        self.canvas_mapa = FigureCanvas(self.fig_mapa)
        self.ax_mapa = self.fig_mapa.add_subplot(111)
        layout_mapas.addWidget(self.canvas_mapa, 0, 0, 1, 2)

        self.fig_temp = Figure(figsize=(4, 2.5), facecolor='#050510')
        self.canvas_temp = FigureCanvas(self.fig_temp)
        self.ax_temp = self.fig_temp.add_subplot(111)
        layout_mapas.addWidget(self.canvas_temp, 1, 0)

        self.fig_lat = Figure(figsize=(4, 2.5), facecolor='#050510')
        self.canvas_lat = FigureCanvas(self.fig_lat)
        self.ax_lat = self.fig_lat.add_subplot(111)
        layout_mapas.addWidget(self.canvas_lat, 1, 1)

        tabs.addTab(widget_mapas, "📊 Mapas e Gráficos")

        layout_principal.addWidget(tabs)

        # Pré-calcular esfera suave
        self.preparar_esfera_suave()

        # Timer
        self.timer = QTimer()
        self.timer.timeout.connect(self.loop_simulacao)
        self.timer.start(200)

    def preparar_esfera_suave(self):
        """Cria esfera com maior resolução para suavidade"""
        n_u, n_v = 100, 50
        u = np.linspace(0, 2 * np.pi, n_u)
        v = np.linspace(0, np.pi, n_v)
        self.esfera_x = np.outer(np.cos(u), np.sin(v))
        self.esfera_y = np.outer(np.sin(u), np.sin(v))
        self.esfera_z = np.outer(np.ones(n_u), np.cos(v))

    def aplicar_parametros(self):
        """Aplica os parâmetros editados pelo usuário"""
        try:
            for key, inp in self.inputs.items():
                self.params[key] = float(inp.text())
            
            gcm_lib.gcm_set_co2(ctypes.c_double(self.params['co2_ppm']))
            self.calcular_instantaneo()
        except ValueError:
            pass

    def calcular_instantaneo(self):
        """Calcula valores instantâneos baseados nos parâmetros"""
        S0 = self.params['S0']
        co2 = self.params['co2_ppm']
        sigma = self.params['sigma']
        alpha = 0.30  # Albedo médio

        Q_in = (S0 / 4) * (1 - alpha)
        self.lbl_Q_in.setText(f"Q_in = {Q_in:.1f} W/m²")

        # Forçamento radiativo do CO2
        delta_F = 5.35 * np.log(co2 / 280.0)
        self.lbl_forcamento.setText(f"ΔF_CO₂ = {delta_F:.2f} W/m²")

        # Temperatura de equilíbrio (sem efeito estufa)
        T_eq = (Q_in / sigma) ** 0.25
        self.lbl_equil.setText(f"T_eq (s/ estufa) = {T_eq - 273.15:.1f}°C ({T_eq:.1f}K)")

        # Q_out estimado
        T_atual = 288.0  # Aproximação
        Q_out = sigma * (T_atual ** 4) * 0.6
        self.lbl_Q_out.setText(f"Q_out ≈ {Q_out:.1f} W/m²")

    def avancar_dias(self, n_dias):
        dt = 3600.0 * 24.0
        for _ in range(n_dias):
            gcm_lib.gcm_step(ctypes.c_double(dt))
            self.contador_dias += 1

    def reiniciar_simulacao(self):
        gcm_lib.gcm_reset()
        gcm_lib.gcm_set_co2(ctypes.c_double(self.params['co2_ppm']))
        self.contador_dias = 0
        self.historico_temp.clear()
        self.temp_referencia = None
        self.rotacao_esfera = 0

    def loop_simulacao(self):
        dt = 3600.0 * 24.0
        for _ in range(2):
            gcm_lib.gcm_step(ctypes.c_double(dt))
            self.contador_dias += 1

        gcm_lib.gcm_get_temp(self.temp_ptr)
        temp_grid = self.temp_buffer.reshape((self.n_lat, self.n_lon)) - 273.15

        temp_media = np.nanmean(temp_grid)
        temp_eq = np.nanmean(temp_grid[self.n_lat//2-3:self.n_lat//2+3, :])
        temp_polo = np.nanmean(temp_grid[0:4, :])

        if self.temp_referencia is None:
            self.temp_referencia = temp_media

        delta_t = temp_media - self.temp_referencia

        self.historico_temp.append(temp_media)
        if len(self.historico_temp) > 300:
            self.historico_temp.pop(0)

        # Atualizar labels
        self.lbl_dias.setText(f"Dias: {self.contador_dias}")
        self.lbl_temp.setText(f"T Média: {temp_media:.2f}°C")
        self.lbl_temp_eq.setText(f"T Equador: {temp_eq:.2f}°C")
        self.lbl_temp_polo.setText(f"T Polo: {temp_polo:.2f}°C")
        self.lbl_delta.setText(f"ΔT = {delta_t:+.2f}°C")
        self.lbl_delta.setStyleSheet(f"color: {'#ff4444' if delta_t > 0 else '#44ff44'}; font-weight: bold;")

        self.calcular_instantaneo()

        # === ESFERA 3D SUAVE ===
        self.ax_esfera.clear()
        self.ax_esfera.set_facecolor('#050510')
        
        # Interpolar para suavizar
        temp_smooth = zoom(temp_grid, (1, 2), order=1)
        temp_norm = (temp_smooth - (-40)) / (60 - (-40))
        temp_norm = np.clip(temp_norm, 0, 1)
        
        # Criar cores suaves
        colors = matplotlib.cm.coolwarm(temp_norm.T)
        
        # Rotação automática
        self.rotacao_esfera += 2
        self.ax_esfera.view_init(elev=20, azim=self.rotacao_esfera)
        
        self.ax_esfera.plot_surface(self.esfera_x, self.esfera_y, self.esfera_z, 
                                     facecolors=colors, rstride=1, cstride=1,
                                     antialiased=True, shade=False, alpha=0.95)
        
        self.ax_esfera.set_xlim([-1.1, 1.1])
        self.ax_esfera.set_ylim([-1.1, 1.1])
        self.ax_esfera.set_zlim([-1.1, 1.1])
        self.ax_esfera.set_axis_off()
        self.ax_esfera.set_title(f"Terra 3D | CO₂: {self.params['co2_ppm']:.0f} ppm | Ano {self.contador_dias//365}", 
                                  color='white', fontsize=14, pad=10)

        # === MAPA 2D ===
        self.ax_mapa.clear()
        self.ax_mapa.set_facecolor('#050510')
        im = self.ax_mapa.imshow(temp_grid, cmap='coolwarm', interpolation='bicubic',
                                  extent=[-180, 180, -90, 90], vmin=-40, vmax=45, aspect='auto')
        self.ax_mapa.set_title("Mapa de Temperatura Global", color='white', fontsize=11)
        self.ax_mapa.set_xlabel("Longitude", color='white')
        self.ax_mapa.set_ylabel("Latitude", color='white')
        self.ax_mapa.tick_params(colors='white')

        # === GRÁFICO TEMPORAL ===
        self.ax_temp.clear()
        self.ax_temp.set_facecolor('#050510')
        self.ax_temp.plot(self.historico_temp, color='#ff6b6b', linewidth=1.5)
        self.ax_temp.set_title("Evolução Temporal", color='white', fontsize=10)
        self.ax_temp.tick_params(colors='white')
        self.ax_temp.grid(True, color='#222', linestyle='--', linewidth=0.5)

        # === PERFIL LATITUDINAL ===
        self.ax_lat.clear()
        self.ax_lat.set_facecolor('#050510')
        perfil = np.nanmean(temp_grid, axis=1)
        lats = np.linspace(-90, 90, self.n_lat)
        self.ax_lat.plot(lats, perfil, color='#4ecdc4', linewidth=2)
        self.ax_lat.fill_between(lats, perfil, -50, alpha=0.3, color='#4ecdc4')
        self.ax_lat.set_title("Perfil Latitudinal", color='white', fontsize=10)
        self.ax_lat.tick_params(colors='white')
        self.ax_lat.set_xlim(-90, 90)

        self.canvas_esfera.draw()
        self.canvas_mapa.draw()
        self.canvas_temp.draw()
        self.canvas_lat.draw()

if __name__ == "__main__":
    app = QApplication(sys.argv)
    window = VisualizadorClima()
    window.show()
    sys.exit(app.exec_())
