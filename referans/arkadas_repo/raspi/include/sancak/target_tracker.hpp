/**
 * @file target_tracker.hpp
 * @brief Sancak Hava Savunma Sistemi - Çoklu Hedef Takip Sistemi
 *
 * SORT tabanlı takip: Kalman + Hungarian eşleştirme.
 * Hedef kayıplarında (occlusion) coasting ile ID sürekliliği sağlar.
 *
 * @author Sancak Takımı
 * @date 2026
 */
#pragma once

#include "sancak/types.hpp"
#include "sancak/config_manager.hpp"

#include <vector>
#include <unordered_map>

namespace sancak {

/**
 * @class TargetTracker
 * @brief SORT tabanlı çoklu hedef takip sistemi
 *
 * Algoritma:
 *  1. Her track için Kalman predict() (coasting)
 *  2. IoU tabanlı cost matrisi oluştur
 *  3. Hungarian ile global optimum eşleşme çöz
 *  4. Eşleşenlerde Kalman correct(), eşleşmeyenlerde coasting
 *  5. max_lost_frames geçenleri sil
 *  6. Hızı Kalman state vektöründen (vx, vy) üret
 */
class TargetTracker {
public:
    TargetTracker() = default;

    /**
     * @brief Konfigürasyon ile başlat
     */
    void initialize(const TrackingConfig& config);

    /**
     * @brief Yeni frame tespitlerini işle ve track'leri güncelle
     * @param detections Güncel frame tespitleri
        * @param fps Güncel işleme hızı (frame/s)
     * @return Aktif track'lerin listesi
     */
        std::vector<TrackedTarget>& update(const std::vector<Detection>& detections, double fps);

    /**
     * @brief Tüm track'leri sıfırla
     */
    void reset();

    /**
     * @brief Aktif track sayısı
     */
    size_t activeCount() const;

    /**
     * @brief En öncelikli düşman hedefini döndür
     */
    const TrackedTarget* getPriorityTarget() const;

private:
    /// SORT: tek track için Kalman başlat
    static void initializeKalman(TrackedTarget& track, const Detection& det);

    /// SORT: predict adımı sonrası bbox + hız güncelle
    static void predictTrack(TrackedTarget& track, float dt);

    /// SORT: ölçüm ile düzeltme
    static void correctTrack(TrackedTarget& track, const Detection& det);

    /// Güvenli bbox üretimi
    static cv::Rect2f bboxFromState(const cv::Mat& state);

    /// Değer geçerlilik denetimi
    static bool isFinite(float v);

    /// İki bounding box arası IoU hesapla
    static float computeIoU(const cv::Rect2f& a, const cv::Rect2f& b);

    /// Bounding box merkezi
    static cv::Point2f getCenter(const cv::Rect2f& r);

    /// İki bbox merkezi arası Öklid mesafesi (px)
    static float centerDistance(const cv::Rect2f& a, const cv::Rect2f& b);

    /// Hungarian için cost matrisi + eşleşme çözümü
    std::vector<std::pair<int, int>> matchDetections(
        const std::vector<Detection>& detections) const;

    /// Yeni track ID üret
    int nextTrackId();

    /// Öncelik skoru hesapla
    static float priorityScore(const TrackedTarget& t);

    TrackingConfig config_;
    std::vector<TrackedTarget> tracks_;
    int next_id_ = 0;
};

} // namespace sancak

