#include "pen.h"

Pen::Pen(Drawing drawing, float scale) : drawing_(std::move(drawing)), speed_(SPEED * scale) {
    duration_ = inkLength(drawing_) / speed_;
    if (!drawing_.empty()) duration_ += LIFT * (drawing_.size() - 1);
}

Drawing Pen::after(float seconds) const {
    Drawing result;
    for (const Stroke& stroke : drawing_) {
        if (seconds <= 0.0f) break;
        const float time = inkLength({stroke}) / speed_;
        for (Stroke& part : firstPart({stroke}, time > 0.0f ? std::min(seconds / time, 1.0f) : 1.0f))
            result.push_back(std::move(part));
        seconds -= time + LIFT;
    }
    return result;
}

bool Pen::isDown(float seconds) const {
    for (const Stroke& stroke : drawing_) {
        if (seconds < 0.0f) return false;
        const float time = inkLength({stroke}) / speed_;
        if (seconds < time) return true;
        seconds -= time + LIFT;
    }
    return false;
}
