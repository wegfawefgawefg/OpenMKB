#include "stage/stage.hpp"

// decomp: interpolate_keyframes
float interpolate(const std::vector<Keyframe>& keys, float seconds) {
    if (keys.size() < 2 || seconds <= keys.front().seconds) {
        return keys.front().value;
    }
    if (seconds >= keys.back().seconds) {
        return keys.back().value;
    }
    std::size_t next = 1;
    while (next < keys.size() - 1 && keys[next].seconds <= seconds) {
        next += 1;
    }
    const Keyframe& from = keys[next - 1];
    const Keyframe& to = keys[next];
    const float span = to.seconds - from.seconds;
    const float t = (seconds - from.seconds) / span;
    switch (from.ease) {
    case Ease::step:
        return from.value;
    case Ease::linear:
        return static_cast<float>(from.value * (1.0 - t) + to.value * t);
    case Ease::cubic:
        break;
    }
    const float t2 = t * t;
    const float t3 = t2 * t;
    const float value = static_cast<float>(from.value * (1.0 + (2.0 * t3 - 3.0 * t2)) +
                                           to.value * (-2.0 * t3 + 3.0 * t2));
    return static_cast<float>(
        value + span * (from.tangent_out * (t + (t3 - 2.0 * t2)) + to.tangent_in * (t3 - t2)));
}

// decomp: race_path_point
Vec3 path_point(const RacePath& path, float dist) {
    return {interpolate(path.x, dist), interpolate(path.y, dist), interpolate(path.z, dist)};
}
