import sys
from PySide6.QtWidgets import *
from PySide6.QtCore import *

def merkezde_goster(pencere):
    ekran = QApplication.primaryScreen().geometry()
    boyut = pencere.frameGeometry()
    x = (ekran.width() - boyut.width()) // 2
    y = (ekran.height() - boyut.height()) // 2
    pencere.move(x, y)

class KameraGoruntusu(QFrame):
    def __init__(self, metin="Görüntü Alanı"):
        super().__init__()
        self.setStyleSheet("background:#111; border:2px dashed #555;")
        etiket = QLabel(metin, self)
        etiket.setStyleSheet("color:white; font-size:18px;")
        etiket.setAlignment(Qt.AlignCenter)
        kutu = QVBoxLayout(self)
        kutu.addWidget(etiket)

class AnaMenuSayfasi(QWidget):
    def __init__(self, gezinme_fonksiyonu):
        super().__init__()
        kutu = QVBoxLayout(self)
        baslik = QLabel("Görev Seçme Menüsü — Sancak")
        baslik.setAlignment(Qt.AlignCenter)
        baslik.setStyleSheet("font-size:18px; font-weight:bold;")

        dugme_g1 = QPushButton("Görev 1")
        dugme_g2 = QPushButton("Görev 2")
        dugme_g3 = QPushButton("Görev 3")
        dugme_manuel = QPushButton("Manuel Mod")
        dugme_cikis = QPushButton("Çıkış")

        for dugme in (dugme_g1, dugme_g2, dugme_g3, dugme_manuel, dugme_cikis):
            dugme.setMinimumHeight(80)
            dugme.setStyleSheet("font-size:16px; font-weight:bold;")

        kutu.addWidget(baslik)
        kutu.addStretch()
        kutu.addWidget(dugme_g1)
        kutu.addWidget(dugme_g2)
        kutu.addWidget(dugme_g3)
        kutu.addWidget(dugme_manuel)
        kutu.addWidget(dugme_cikis)
        kutu.addStretch()

        self.dugme_manuel = dugme_manuel
        self.dugme_g1 = dugme_g1
        self.dugme_g2 = dugme_g2
        self.dugme_g3 = dugme_g3
        self.dugme_cikis = dugme_cikis

    def uygulamayi_kapat(self):
        QApplication.quit()

class ManuelModSayfasi(QWidget):
    def __init__(self, geri_don_fonksiyonu):
        super().__init__()
        kok = QHBoxLayout(self)
        kok.addWidget(KameraGoruntusu("Manuel Mod Görüntü"), 3)

        kenar = QVBoxLayout()

        self.dugme_geri = QPushButton("Ana Menüye Dön")
        self.dugme_geri.setMinimumHeight(100)
        self.dugme_geri.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_geri)

        self.dugme_yasakli = QPushButton("Yasaklı Alanı Belirle")
        self.dugme_yasakli.setMinimumHeight(100)
        self.dugme_yasakli.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_yasakli)

        self.grup = QGroupBox("Alan Girdi")
        self.form = QFormLayout(self.grup)
        self.sayi_yasakli1 = QSpinBox()
        self.sayi_yasakli2 = QSpinBox()
        self.form.addRow("Yasaklı Alan Açısı Yatay1:", self.sayi_yasakli1)
        self.form.addRow("Yasaklı Alan Açısı Yatay2:", self.sayi_yasakli2)
        kenar.addWidget(self.grup)

        self.grup2 = QGroupBox("Motor Bilgisi")
        self.form2 = QFormLayout(self.grup2)
        self.sayi_motor_yatay = QSpinBox()
        self.sayi_motor_dikey = QSpinBox()
        self.form2.addRow("Motor Açısı Yatay:", self.sayi_motor_yatay)
        self.form2.addRow("Motor Açısı Dikey:", self.sayi_motor_dikey)
        kenar.addWidget(self.grup2)

        kenar.addStretch()
        kok.addLayout(kenar, 1)

class GorevSayfasi1(QWidget):
    def __init__(self, geri_don_fonksiyonu):
        super().__init__()
        kok = QHBoxLayout(self)
        kok.addWidget(KameraGoruntusu("Görev 1 Görüntü"), 3)

        kenar = QVBoxLayout()

        self.dugme_geri = QPushButton("Ana Menüye Dön")
        self.dugme_geri.setMinimumHeight(100)
        self.dugme_geri.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_geri)

        self.dugme_takip = QPushButton("Hedefe Takip Emri Ver")
        self.dugme_takip.setMinimumHeight(100)
        self.dugme_takip.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_takip)
        
        self.dugme_atis = QPushButton("Hedefe Atış İzni Ver")
        self.dugme_atis.setMinimumHeight(100)
        self.dugme_atis.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_atis)

        self.grup2 = QGroupBox("Motor Bilgisi")
        self.form2 = QFormLayout(self.grup2)
        self.sayi_motor_yatay = QSpinBox()
        self.sayi_motor_dikey = QSpinBox()
        self.form2.addRow("Motor Açısı Yatay:", self.sayi_motor_yatay)
        self.form2.addRow("Motor Açısı Dikey:", self.sayi_motor_dikey)
        kenar.addWidget(self.grup2)

        kenar.addStretch()
        kok.addLayout(kenar, 1)

class GorevSayfasi2(QWidget):
    def __init__(self, geri_don_fonksiyonu):
        super().__init__()
        kok = QHBoxLayout(self)
        kok.addWidget(KameraGoruntusu("Görev 2 Görüntü"), 3)

        kenar = QVBoxLayout()

        self.dugme_geri = QPushButton("Ana Menüye Dön")
        self.dugme_geri.setMinimumHeight(100)
        self.dugme_geri.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_geri)

        self.dugme_baslat = QPushButton("Görevi Başlat")
        self.dugme_baslat.setMinimumHeight(100)
        self.dugme_baslat.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_baslat)

        self.grup2 = QGroupBox("Motor Bilgisi")
        self.form2 = QFormLayout(self.grup2)
        self.sayi_motor_yatay = QSpinBox()
        self.sayi_motor_dikey = QSpinBox()
        self.form2.addRow("Motor Açısı Yatay:", self.sayi_motor_yatay)
        self.form2.addRow("Motor Açısı Dikey:", self.sayi_motor_dikey)
        kenar.addWidget(self.grup2)

        kenar.addStretch()
        kok.addLayout(kenar, 1)

class GorevSayfasi3(QWidget):
    def __init__(self, geri_don_fonksiyonu):
        super().__init__()
        kok = QHBoxLayout(self)
        kok.addWidget(KameraGoruntusu("Görev 3 Görüntü"), 3)

        kenar = QVBoxLayout()

        self.dugme_geri = QPushButton("Ana Menüye Dön")
        self.dugme_geri.setMinimumHeight(100)
        self.dugme_geri.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_geri)

        self.dugme_nesne = QPushButton("Angaje Olunacak Nesne Bilgisi Al")
        self.dugme_nesne.setMinimumHeight(100)
        self.dugme_nesne.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_nesne)
        
        self.dugme_manuel = QPushButton("Manuel Mod")
        self.dugme_manuel.setMinimumHeight(100)
        self.dugme_manuel.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_manuel)
        
        self.dugme_alan = QPushButton("Alan Bilgisi Al")
        self.dugme_alan.setMinimumHeight(100)
        self.dugme_alan.setStyleSheet("font-size:16px; font-weight:bold;")
        kenar.addWidget(self.dugme_alan)

        self.grup = QGroupBox("Alan Girdi")
        self.form = QFormLayout(self.grup)
        self.sayi_yasakli1 = QSpinBox()
        self.sayi_yasakli2 = QSpinBox()
        self.form.addRow("Yasaklı Alan Açısı 1:", self.sayi_yasakli1)
        self.form.addRow("Yasaklı Alan Açısı 2:", self.sayi_yasakli2)
        kenar.addWidget(self.grup)

        self.grup2 = QGroupBox("Motor Bilgisi")
        self.form2 = QFormLayout(self.grup2)
        self.sayi_motor_yatay = QSpinBox()
        self.sayi_motor_dikey = QSpinBox()
        self.sayi_tahta = QSpinBox()
        self.sayi_cisim = QSpinBox()
        self.form2.addRow("Motor Açısı Yatay:", self.sayi_motor_yatay)
        self.form2.addRow("Motor Açısı Dikey:", self.sayi_motor_dikey)
        self.form2.addRow("Hedef Tahtası:", self.sayi_tahta)
        self.form2.addRow("Angaje Cisim Yerleri:", self.sayi_cisim)
        kenar.addWidget(self.grup2)

        kenar.addStretch()
        kok.addLayout(kenar, 1)