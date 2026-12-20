#pragma once

namespace dt {
// Opt-in: slow an empty hosted site after 30 seconds; wake on a pending peer.
// Inspired by https://github.com/EvanTrow/dirt-town-server/pull/10 (Thodde26).
class IdlePacing {
    double emptySince_ = -1;
public:
    int Target(double now, bool hosting, bool hasPeers, int activeFps, int idleFps) {
        if (!hosting || hasPeers || idleFps <= 0 || idleFps >= activeFps) {
            emptySince_ = -1;
            return activeFps;
        }
        if (emptySince_ < 0 || now < emptySince_) emptySince_ = now;
        return now - emptySince_ >= 30.0 ? idleFps : activeFps;
    }
};
}
