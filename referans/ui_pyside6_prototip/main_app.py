import sys
import os
from PySide6.QtWidgets import *
from PySide6.QtCore import *
from PySide6.QtUiTools import QUiLoader
from ui_design import KameraGoruntusu, merkezde_goster

class UISayfaAnaMenu(QWidget):
    def __init__(self, gezinme_fonksiyonu):
        super().__init__()
        self.gezinme_fonksiyonu = gezinme_fonksiyonu
        
        yukleyici = QUiLoader()
        ui_dosyasi = os.path.join(os.path.dirname(__file__), "main_menu.ui")
        
        if os.path.exists(ui_dosyasi):
            self.ui = yukleyici.load(ui_dosyasi)
        else:
            self.ui = self.yedek_ui_olustur()
        
        kutu = QVBoxLayout(self)
        kutu.setContentsMargins(0, 0, 0, 0)
        kutu.addWidget(self.ui)
        
        if hasattr(self.ui, 'btn_manual'):
            self.dugme_manuel = self.ui.btn_manual
            self.dugme_g1 = self.ui.btn_g1
            self.dugme_g2 = self.ui.btn_g2
            self.dugme_g3 = self.ui.btn_g3
            self.dugme_cikis = self.ui.btn_exit
            self.dugme_cikis.clicked.connect(self.uygulamayi_kapat)
        else:
            self.dugme_cikis.clicked.connect(self.uygulamayi_kapat)
    
    def yedek_ui_olustur(self):
        widget = QWidget()
        kutu = QVBoxLayout(widget)
        
        baslik = QLabel("Görev Seçme Menüsü — Sancak")
        baslik.setAlignment(Qt.AlignCenter)
        baslik.setStyleSheet("font-size:18px; font-weight:bold;")
        kutu.addWidget(baslik)
        
        kutu.addStretch()
        
        self.dugme_g1 = QPushButton("Görev 1")
        self.dugme_g2 = QPushButton("Görev 2")
        self.dugme_g3 = QPushButton("Görev 3")
        self.dugme_manuel = QPushButton("Manuel Mod")
        self.dugme_cikis = QPushButton("Çıkış")
        
        for dugme in [self.dugme_g1, self.dugme_g2, self.dugme_g3, self.dugme_manuel, self.dugme_cikis]:
            dugme.setMinimumHeight(60)
            dugme.setStyleSheet("font-size:16px; font-weight:bold;")
            kutu.addWidget(dugme)
        
        kutu.addStretch()
        return widget
    
    def uygulamayi_kapat(self):
        QApplication.quit()

class UISayfaManuelMod(QWidget):
    def __init__(self, geri_don_fonksiyonu):
        super().__init__()
        
        yukleyici = QUiLoader()
        ui_dosyasi = os.path.join(os.path.dirname(__file__), "manual_mode.ui")
        
        if os.path.exists(ui_dosyasi):
            self.ui = yukleyici.load(ui_dosyasi)
        else:
            from ui_design import ManuelModSayfasi
            self.ui = ManuelModSayfasi(geri_don_fonksiyonu)
        
        kutu = QVBoxLayout(self)
        kutu.setContentsMargins(0, 0, 0, 0)
        kutu.addWidget(self.ui)
        
        if hasattr(self.ui, 'btn_back'):
            self.dugme_geri = self.ui.btn_back
        else:
            self.dugme_geri = self.ui.dugme_geri

class UISayfaGorev1(QWidget):
    def __init__(self, geri_don_fonksiyonu):
        super().__init__()
        
        yukleyici = QUiLoader()
        ui_dosyasi = os.path.join(os.path.dirname(__file__), "task_page1.ui")
        
        if os.path.exists(ui_dosyasi):
            self.ui = yukleyici.load(ui_dosyasi)
        else:
            from ui_design import GorevSayfasi1
            self.ui = GorevSayfasi1(geri_don_fonksiyonu)
        
        kutu = QVBoxLayout(self)
        kutu.setContentsMargins(0, 0, 0, 0)
        kutu.addWidget(self.ui)
        
        if hasattr(self.ui, 'btn_back'):
            self.dugme_geri = self.ui.btn_back
        else:
            self.dugme_geri = self.ui.dugme_geri

class UISayfaGorev2(QWidget):
    def __init__(self, geri_don_fonksiyonu):
        super().__init__()
        
        yukleyici = QUiLoader()
        ui_dosyasi = os.path.join(os.path.dirname(__file__), "task_page2.ui")
        
        if os.path.exists(ui_dosyasi):
            self.ui = yukleyici.load(ui_dosyasi)
        else:
            from ui_design import GorevSayfasi2
            self.ui = GorevSayfasi2(geri_don_fonksiyonu)
        
        kutu = QVBoxLayout(self)
        kutu.setContentsMargins(0, 0, 0, 0)
        kutu.addWidget(self.ui)
        
        if hasattr(self.ui, 'btn_back'):
            self.dugme_geri = self.ui.btn_back
        else:
            self.dugme_geri = self.ui.dugme_geri

class UISayfaGorev3(QWidget):
    def __init__(self, geri_don_fonksiyonu):
        super().__init__()
        
        yukleyici = QUiLoader()
        ui_dosyasi = os.path.join(os.path.dirname(__file__), "task_page3.ui")
        
        if os.path.exists(ui_dosyasi):
            self.ui = yukleyici.load(ui_dosyasi)
        else:
            from ui_design import GorevSayfasi3
            self.ui = GorevSayfasi3(geri_don_fonksiyonu)
        
        kutu = QVBoxLayout(self)
        kutu.setContentsMargins(0, 0, 0, 0)
        kutu.addWidget(self.ui)
        
        if hasattr(self.ui, 'btn_back'):
            self.dugme_geri = self.ui.btn_back
        else:
            self.dugme_geri = self.ui.dugme_geri

class AnaPencere(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("Sancak Görev Arayüzü")
        self.sayfalar = QStackedWidget()
        self.setCentralWidget(self.sayfalar)

        self.sayfa_ana = UISayfaAnaMenu(self.gezin)
        self.sayfa_manuel = UISayfaManuelMod(lambda: self.gezin(0))
        self.sayfa_g1 = UISayfaGorev1(lambda: self.gezin(0))
        self.sayfa_g2 = UISayfaGorev2(lambda: self.gezin(0))
        self.sayfa_g3 = UISayfaGorev3(lambda: self.gezin(0))

        self.sayfalar.addWidget(self.sayfa_ana)
        self.sayfalar.addWidget(self.sayfa_manuel)
        self.sayfalar.addWidget(self.sayfa_g1)
        self.sayfalar.addWidget(self.sayfa_g2)
        self.sayfalar.addWidget(self.sayfa_g3)

        self.baglantilari_kur()
        self.gezin(0)

    def baglantilari_kur(self):
        if hasattr(self.sayfa_ana, 'dugme_manuel') and self.sayfa_ana.dugme_manuel:
            self.sayfa_ana.dugme_manuel.clicked.connect(lambda: self.gezin(1))
        if hasattr(self.sayfa_ana, 'dugme_g1') and self.sayfa_ana.dugme_g1:
            self.sayfa_ana.dugme_g1.clicked.connect(lambda: self.gezin(2))
        if hasattr(self.sayfa_ana, 'dugme_g2') and self.sayfa_ana.dugme_g2:
            self.sayfa_ana.dugme_g2.clicked.connect(lambda: self.gezin(3))
        if hasattr(self.sayfa_ana, 'dugme_g3') and self.sayfa_ana.dugme_g3:
            self.sayfa_ana.dugme_g3.clicked.connect(lambda: self.gezin(4))
        if hasattr(self.sayfa_ana, 'dugme_cikis') and self.sayfa_ana.dugme_cikis:
            self.sayfa_ana.dugme_cikis.clicked.connect(self.sayfa_ana.uygulamayi_kapat)
        
        if hasattr(self.sayfa_manuel, 'dugme_geri') and self.sayfa_manuel.dugme_geri:
            self.sayfa_manuel.dugme_geri.clicked.connect(lambda: self.gezin(0))
        
        if hasattr(self.sayfa_g1, 'dugme_geri') and self.sayfa_g1.dugme_geri:
            self.sayfa_g1.dugme_geri.clicked.connect(lambda: self.gezin(0))
        
        if hasattr(self.sayfa_g2, 'dugme_geri') and self.sayfa_g2.dugme_geri:
            self.sayfa_g2.dugme_geri.clicked.connect(lambda: self.gezin(0))
        
        if hasattr(self.sayfa_g3, 'dugme_geri') and self.sayfa_g3.dugme_geri:
            self.sayfa_g3.dugme_geri.clicked.connect(lambda: self.gezin(0))

    def gezin(self, indeks):
        self.sayfalar.setCurrentIndex(indeks)
        if indeks == 0:
            self.showNormal()
            self.setFixedSize(self.sayfa_ana.ui.size())
            merkezde_goster(self)
        else:
            self.setFixedSize(16777215, 16777215)
            if not self.isMaximized():
                self.showMaximized()

def ana():
    uygulama = QApplication(sys.argv)
    pencere = AnaPencere()
    pencere.show()
    sys.exit(uygulama.exec())

if __name__ == "__main__":
    ana()