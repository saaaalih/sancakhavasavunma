"""Balon segmentasyonu — HSV maske + geometri testleri.

KTR kriterleri:
    Dairesellik = 4*pi*A / P^2 > 0.6
    Dışbükeylik (convexity) = alan / dışbükey zarf alanı > 0.85

Referans C++: referans/arkadas_repo/raspi/src/sancak/balloon_segmentor.cpp
"""
from __future__ import annotations

import math
from dataclasses import dataclass

import cv2
import numpy as np


@dataclass
class HsvRange:
    h_min: int = 5
    h_max: int = 25
    s_min: int = 100
    s_max: int = 255
    v_min: int = 100
    v_max: int = 255


@dataclass
class BalloonHit:
    cx: float
    cy: float
    radius: float
    circularity: float
    convexity: float


def find_balloon(
    frame_bgr: np.ndarray,
    hsv_range: HsvRange = HsvRange(),
    min_radius: float = 8.0,
    max_radius: float = 200.0,
    min_circularity: float = 0.6,
    min_convexity: float = 0.85,
) -> BalloonHit | None:
    """Kare (veya ROI) içinde kriterleri geçen en büyük balonu bul."""
    hsv = cv2.cvtColor(frame_bgr, cv2.COLOR_BGR2HSV)
    lower = (hsv_range.h_min, hsv_range.s_min, hsv_range.v_min)
    upper = (hsv_range.h_max, hsv_range.s_max, hsv_range.v_max)
    mask = cv2.inRange(hsv, lower, upper)

    kernel = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5))
    mask = cv2.morphologyEx(mask, cv2.MORPH_OPEN, kernel)
    mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, kernel)

    contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    best: BalloonHit | None = None
    for c in contours:
        area = cv2.contourArea(c)
        perimeter = cv2.arcLength(c, closed=True)
        if perimeter <= 0 or area <= 0:
            continue

        circularity = 4.0 * math.pi * area / (perimeter * perimeter)
        hull_area = cv2.contourArea(cv2.convexHull(c))
        convexity = area / hull_area if hull_area > 0 else 0.0

        (cx, cy), radius = cv2.minEnclosingCircle(c)
        if not (min_radius <= radius <= max_radius):
            continue
        if circularity < min_circularity or convexity < min_convexity:
            continue
        if best is None or radius > best.radius:
            best = BalloonHit(cx, cy, radius, circularity, convexity)
    return best
