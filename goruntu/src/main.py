"""SANCAK görüntü işleme prototipi — webcam/video demo.

Kullanım:
    py src/main.py                  # webcam
    py src/main.py --video x.mp4    # video dosyası (donanımsız test)
    q ile çık.
"""
from __future__ import annotations

import argparse

import cv2

from segmentation import find_balloon


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--video", default=None, help="video dosyası (yoksa webcam)")
    ap.add_argument("--camera", type=int, default=0, help="kamera indeksi")
    args = ap.parse_args()

    cap = cv2.VideoCapture(args.video if args.video else args.camera)
    if not cap.isOpened():
        raise SystemExit("Kamera/video açılamadı")

    while True:
        ok, frame = cap.read()
        if not ok:
            break

        hit = find_balloon(frame)
        if hit is not None:
            center = (int(hit.cx), int(hit.cy))
            cv2.circle(frame, center, int(hit.radius), (0, 255, 0), 2)
            cv2.drawMarker(frame, center, (0, 0, 255), cv2.MARKER_CROSS, 20, 2)
            cv2.putText(
                frame,
                f"dairesellik={hit.circularity:.2f} disbukeylik={hit.convexity:.2f}",
                (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2,
            )

        cv2.imshow("SANCAK goruntu prototip", frame)
        if cv2.waitKey(1) & 0xFF == ord("q"):
            break

    cap.release()
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
