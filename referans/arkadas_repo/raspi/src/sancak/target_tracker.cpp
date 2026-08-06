/**
 * @file target_tracker.cpp
 * @brief SORT tabanlı çoklu hedef takip implementasyonu
 *
 * Kalman filter + Hungarian eşleştirme + occlusion coasting.
 */
#include "sancak/target_tracker.hpp"
#include "sancak/logger.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace sancak {

namespace {
constexpr std::size_t kAffiliationHistoryMax = 5;
constexpr float kLargeCost = 1.0e6f;

Affiliation majorityAffiliation(const std::deque<Affiliation>& hist, Affiliation fallback) {
    int friend_count = 0;
    int foe_count = 0;
    int unknown_count = 0;
    for (Affiliation a : hist) {
        switch (a) {
            case Affiliation::Friend:  friend_count++; break;
            case Affiliation::Foe:     foe_count++; break;
            default:                   unknown_count++; break;
        }
    }

    if (friend_count > foe_count && friend_count > unknown_count) return Affiliation::Friend;
    if (foe_count > friend_count && foe_count > unknown_count) return Affiliation::Foe;
    if (unknown_count > friend_count && unknown_count > foe_count) return Affiliation::Unknown;
    return fallback;
}

// Hungarian (Munkres) - minimum cost assignment, rectangular destekli.
std::vector<int> hungarianSolve(const std::vector<std::vector<float>>& input_cost) {
    const int n_rows = static_cast<int>(input_cost.size());
    const int n_cols = (n_rows > 0) ? static_cast<int>(input_cost[0].size()) : 0;
    const int n = std::max(n_rows, n_cols);
    if (n == 0) return {};

    std::vector<std::vector<float>> cost(n + 1, std::vector<float>(n + 1, 0.0f));
    for (int i = 1; i <= n; ++i) {
        for (int j = 1; j <= n; ++j) {
            if (i <= n_rows && j <= n_cols) {
                cost[i][j] = input_cost[i - 1][j - 1];
            } else {
                cost[i][j] = kLargeCost;
            }
        }
    }

    std::vector<float> u(n + 1, 0.0f), v(n + 1, 0.0f);
    std::vector<int> p(n + 1, 0), way(n + 1, 0);

    for (int i = 1; i <= n; ++i) {
        p[0] = i;
        int j0 = 0;
        std::vector<float> minv(n + 1, std::numeric_limits<float>::infinity());
        std::vector<char> used(n + 1, false);

        do {
            used[j0] = true;
            const int i0 = p[j0];
            float delta = std::numeric_limits<float>::infinity();
            int j1 = 0;
            for (int j = 1; j <= n; ++j) {
                if (used[j]) continue;
                const float cur = cost[i0][j] - u[i0] - v[j];
                if (cur < minv[j]) {
                    minv[j] = cur;
                    way[j] = j0;
                }
                if (minv[j] < delta) {
                    delta = minv[j];
                    j1 = j;
                }
            }

            for (int j = 0; j <= n; ++j) {
                if (used[j]) {
                    u[p[j]] += delta;
                    v[j] -= delta;
                } else {
                    minv[j] -= delta;
                }
            }
            j0 = j1;
        } while (p[j0] != 0);

        do {
            const int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0 != 0);
    }

    // assignment[row] = col (0-based), -1 if none.
    std::vector<int> assignment(n_rows, -1);
    for (int j = 1; j <= n; ++j) {
        const int i = p[j];
        if (i >= 1 && i <= n_rows && j <= n_cols) {
            assignment[i - 1] = j - 1;
        }
    }
    return assignment;
}
}

void TargetTracker::initialize(const TrackingConfig& config) {
    config_ = config;
    tracks_.clear();
    next_id_ = 0;
    SANCAK_LOG_INFO("Target Tracker (SORT) başlatıldı | IoU eşik: {:.2f} | Merkez mesafe: {:.1f}px | Maks kayıp: {}",
                    config_.iou_threshold, config_.max_center_distance_px, config_.max_lost_frames);
}

bool TargetTracker::isFinite(float v) {
    return std::isfinite(v) != 0;
}

cv::Rect2f TargetTracker::bboxFromState(const cv::Mat& state) {
    // [x, y, vx, vy, w, h]
    const float cx = state.at<float>(0);
    const float cy = state.at<float>(1);
    const float w = std::max(1.0f, state.at<float>(4));
    const float h = std::max(1.0f, state.at<float>(5));

    if (!isFinite(cx) || !isFinite(cy) || !isFinite(w) || !isFinite(h)) {
        return {};
    }

    return cv::Rect2f(cx - w * 0.5f, cy - h * 0.5f, w, h);
}

void TargetTracker::initializeKalman(TrackedTarget& track, const Detection& det) {
    track.kf.init(6, 4, 0, CV_32F);

    // State: [x, y, vx, vy, w, h]
    cv::setIdentity(track.kf.transitionMatrix);
    track.kf.transitionMatrix.at<float>(0, 2) = 1.0f;
    track.kf.transitionMatrix.at<float>(1, 3) = 1.0f;

    // Measurement: [x, y, w, h]
    track.kf.measurementMatrix = cv::Mat::zeros(4, 6, CV_32F);
    track.kf.measurementMatrix.at<float>(0, 0) = 1.0f;
    track.kf.measurementMatrix.at<float>(1, 1) = 1.0f;
    track.kf.measurementMatrix.at<float>(2, 4) = 1.0f;
    track.kf.measurementMatrix.at<float>(3, 5) = 1.0f;

    // Pi 5 için optimize başlangıç gürültüleri
    // Process Noise: konum/hız orta, boyut düşük-orta.
    track.kf.processNoiseCov = cv::Mat::eye(6, 6, CV_32F);
    track.kf.processNoiseCov.at<float>(0, 0) = 1.0e-2f;
    track.kf.processNoiseCov.at<float>(1, 1) = 1.0e-2f;
    track.kf.processNoiseCov.at<float>(2, 2) = 8.0e-2f;
    track.kf.processNoiseCov.at<float>(3, 3) = 8.0e-2f;
    track.kf.processNoiseCov.at<float>(4, 4) = 1.5e-2f;
    track.kf.processNoiseCov.at<float>(5, 5) = 1.5e-2f;

    // Measurement Noise: detektör merkez ve boyut ölçüm gürültüsü.
    track.kf.measurementNoiseCov = cv::Mat::eye(4, 4, CV_32F);
    track.kf.measurementNoiseCov.at<float>(0, 0) = 6.0e-1f;
    track.kf.measurementNoiseCov.at<float>(1, 1) = 6.0e-1f;
    track.kf.measurementNoiseCov.at<float>(2, 2) = 1.0f;
    track.kf.measurementNoiseCov.at<float>(3, 3) = 1.0f;

    cv::setIdentity(track.kf.errorCovPost, cv::Scalar::all(1.0f));

    const cv::Point2f c = getCenter(det.bbox);
    track.kf.statePost = cv::Mat::zeros(6, 1, CV_32F);
    track.kf.statePost.at<float>(0) = c.x;
    track.kf.statePost.at<float>(1) = c.y;
    track.kf.statePost.at<float>(2) = 0.0f;
    track.kf.statePost.at<float>(3) = 0.0f;
    track.kf.statePost.at<float>(4) = std::max(1.0f, det.bbox.width);
    track.kf.statePost.at<float>(5) = std::max(1.0f, det.bbox.height);

    track.kf_initialized = true;
    track.is_coasting = false;
    track.velocity = {0.0f, 0.0f};
}

void TargetTracker::predictTrack(TrackedTarget& track, float dt) {
    if (!track.kf_initialized) return;

    const float dt_safe = (isFinite(dt) && dt > 0.0f) ? dt : 1.0f;
    track.kf.transitionMatrix.at<float>(0, 2) = dt_safe;
    track.kf.transitionMatrix.at<float>(1, 3) = dt_safe;

    const cv::Mat pred = track.kf.predict();
    if (pred.empty()) return;

    const cv::Rect2f pred_bbox = bboxFromState(pred);
    if (pred_bbox.width > 0.0f && pred_bbox.height > 0.0f) {
        track.detection.bbox = pred_bbox;
    }

    const float vx = pred.at<float>(2);
    const float vy = pred.at<float>(3);
    if (isFinite(vx) && isFinite(vy)) {
        track.velocity = cv::Point2f(vx, vy);
    }
}

void TargetTracker::correctTrack(TrackedTarget& track, const Detection& det) {
    if (!track.kf_initialized) {
        initializeKalman(track, det);
        return;
    }

    const cv::Point2f c = getCenter(det.bbox);
    cv::Mat measurement = cv::Mat::zeros(4, 1, CV_32F);
    measurement.at<float>(0) = c.x;
    measurement.at<float>(1) = c.y;
    measurement.at<float>(2) = std::max(1.0f, det.bbox.width);
    measurement.at<float>(3) = std::max(1.0f, det.bbox.height);

    const cv::Mat corrected = track.kf.correct(measurement);
    if (corrected.empty()) return;

    const cv::Rect2f corrected_bbox = bboxFromState(corrected);
    if (corrected_bbox.width > 0.0f && corrected_bbox.height > 0.0f) {
        track.detection.bbox = corrected_bbox;
    } else {
        track.detection.bbox = det.bbox;
    }

    const float vx = corrected.at<float>(2);
    const float vy = corrected.at<float>(3);
    if (isFinite(vx) && isFinite(vy)) {
        track.velocity = cv::Point2f(vx, vy);
    }
}

float TargetTracker::computeIoU(const cv::Rect2f& a, const cv::Rect2f& b) {
    const float x1 = std::max(a.x, b.x);
    const float y1 = std::max(a.y, b.y);
    const float x2 = std::min(a.x + a.width,  b.x + b.width);
    const float y2 = std::min(a.y + a.height, b.y + b.height);

    const float inter_w = std::max(0.0f, x2 - x1);
    const float inter_h = std::max(0.0f, y2 - y1);
    const float inter_area = inter_w * inter_h;

    const float area_a = std::max(0.0f, a.width) * std::max(0.0f, a.height);
    const float area_b = std::max(0.0f, b.width) * std::max(0.0f, b.height);
    const float union_area = area_a + area_b - inter_area;

    if (union_area <= 0.0f || !isFinite(union_area)) return 0.0f;
    const float iou = inter_area / union_area;
    return isFinite(iou) ? std::clamp(iou, 0.0f, 1.0f) : 0.0f;
}

cv::Point2f TargetTracker::getCenter(const cv::Rect2f& r) {
    return cv::Point2f(r.x + r.width * 0.5f, r.y + r.height * 0.5f);
}

float TargetTracker::centerDistance(const cv::Rect2f& a, const cv::Rect2f& b) {
    const cv::Point2f ca = getCenter(a);
    const cv::Point2f cb = getCenter(b);
    const float dx = ca.x - cb.x;
    const float dy = ca.y - cb.y;
    return std::sqrt(dx * dx + dy * dy);
}

std::vector<std::pair<int, int>> TargetTracker::matchDetections(const std::vector<Detection>& detections) const {
    std::vector<std::pair<int, int>> matches;
    if (tracks_.empty() || detections.empty()) return matches;

    std::vector<std::vector<float>> cost(tracks_.size(), std::vector<float>(detections.size(), kLargeCost));

    for (size_t t = 0; t < tracks_.size(); ++t) {
        for (size_t d = 0; d < detections.size(); ++d) {
            const float iou = computeIoU(tracks_[t].detection.bbox, detections[d].bbox);
            const float dist = centerDistance(tracks_[t].detection.bbox, detections[d].bbox);

            // Gating: IoU çok düşükse merkez mesafesi ile ikinci şans.
            const bool pass_iou = (iou >= config_.iou_threshold);
            const bool pass_dist = (dist <= config_.max_center_distance_px);
            if (!pass_iou && !pass_dist) continue;

            // Cost: IoU hatası + küçük mesafe cezası (global optimum için)
            const float dist_norm = std::min(1.0f, dist / std::max(1.0f, config_.max_center_distance_px));
            cost[t][d] = (1.0f - iou) + 0.15f * dist_norm;
        }
    }

    const std::vector<int> assignment = hungarianSolve(cost);
    for (size_t t = 0; t < assignment.size(); ++t) {
        const int d = assignment[t];
        if (d < 0 || d >= static_cast<int>(detections.size())) continue;
        if (cost[t][d] >= kLargeCost * 0.5f) continue;
        matches.emplace_back(static_cast<int>(t), d);
    }

    return matches;
}

std::vector<TrackedTarget>& TargetTracker::update(const std::vector<Detection>& detections, double fps) {
    // 1) Predict (coasting): ölçüm olmasa da track'i ileri taşı.
    constexpr float kFallbackDt = 1.0f / 30.0f;
    float dt = kFallbackDt;
    if (std::isfinite(fps) && fps > 0.0) {
        dt = static_cast<float>(1.0 / fps);
    }
    for (auto& track : tracks_) {
        if (track.kf_initialized) {
            predictTrack(track, dt);
            track.is_coasting = true;
        }
    }

    // 2) Global assignment (Hungarian)
    const auto matches = matchDetections(detections);

    std::vector<bool> track_matched(tracks_.size(), false);
    std::vector<bool> det_matched(detections.size(), false);

    for (const auto& [t_idx, d_idx] : matches) {
        if (t_idx < 0 || d_idx < 0) continue;
        if (t_idx >= static_cast<int>(tracks_.size()) || d_idx >= static_cast<int>(detections.size())) continue;

        track_matched[t_idx] = true;
        det_matched[d_idx] = true;

        auto& track = tracks_[t_idx];
        const auto& det = detections[d_idx];
        const Affiliation prev_aff = track.detection.affiliation;

        correctTrack(track, det);

        // Kalman ile düzeltilmiş bbox üzerinde detection alanlarını güncelle
        const cv::Rect2f fused_bbox = track.detection.bbox;
        track.detection = det;
        track.detection.bbox = fused_bbox;

        track.affiliation_history.push_back(det.affiliation);
        while (track.affiliation_history.size() > kAffiliationHistoryMax) {
            track.affiliation_history.pop_front();
        }

        track.detection.affiliation = majorityAffiliation(track.affiliation_history, prev_aff);
        track.age++;
        track.lost_frames = 0;
        track.is_coasting = false;
    }

    // 3) Unmatched tracks: coasting ve lost sayacı
    for (size_t t = 0; t < tracks_.size(); ++t) {
        if (!track_matched[t]) {
            tracks_[t].lost_frames++;
            tracks_[t].age++;
            tracks_[t].is_coasting = true;
        }
    }

    // 4) Unmatched detections: yeni track
    for (size_t d = 0; d < detections.size(); ++d) {
        if (det_matched[d]) continue;

        TrackedTarget nt;
        nt.track_id = nextTrackId();
        nt.detection = detections[d];
        nt.affiliation_history.clear();
        nt.affiliation_history.push_back(detections[d].affiliation);
        nt.age = 1;
        nt.lost_frames = 0;
        nt.is_coasting = false;
        initializeKalman(nt, detections[d]);
        tracks_.push_back(nt);

        SANCAK_LOG_DEBUG("Yeni SORT hedefi: ID={} | Sınıf={} | Güven={:.2f}",
                         nt.track_id,
                         TargetClassName(nt.detection.target_class),
                         nt.detection.confidence);
    }

    // 5) Yaşayan track'leri koru, aşırı kayıpları sil
    tracks_.erase(
        std::remove_if(tracks_.begin(), tracks_.end(),
                       [this](const TrackedTarget& t) {
                           return t.lost_frames > config_.max_lost_frames;
                       }),
        tracks_.end());

    // 6) Öncelik hesabı (coasting hedefler de alive ama ateş için lost=0 şartı)
    for (auto& t : tracks_) {
        t.is_priority = (IsEnemy(t.detection.target_class) &&
                         t.age >= config_.min_confirm_frames &&
                         t.lost_frames == 0);
    }

    return tracks_;
}

void TargetTracker::reset() {
    tracks_.clear();
    next_id_ = 0;
    SANCAK_LOG_INFO("Target Tracker sıfırlandı");
}

size_t TargetTracker::activeCount() const {
    return std::count_if(tracks_.begin(), tracks_.end(),
                         [](const TrackedTarget& t) { return t.lost_frames == 0; });
}

const TrackedTarget* TargetTracker::getPriorityTarget() const {
    const TrackedTarget* best = nullptr;
    float best_score = -1.0f;

    for (const auto& t : tracks_) {
        if (!t.is_priority) continue;
        const float score = priorityScore(t);
        if (score > best_score) {
            best_score = score;
            best = &t;
        }
    }

    return best;
}

int TargetTracker::nextTrackId() {
    return next_id_++;
}

float TargetTracker::priorityScore(const TrackedTarget& t) {
    const float size_score = t.detection.bbox.width * t.detection.bbox.height / 10000.0f;
    const float conf_score = t.detection.confidence;
    const float balloon_bonus = t.balloon.found ? 2.0f : 0.0f;
    const float age_bonus = std::min(static_cast<float>(t.age) / 10.0f, 1.0f);

    return size_score + conf_score + balloon_bonus + age_bonus;
}

} // namespace sancak

