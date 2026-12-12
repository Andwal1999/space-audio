#include "space/render/Convolver.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace space::render {

void Convolver::Partitioned::init(const std::vector<float>& ir, std::size_t from, std::size_t to, int b) {
    block = b;
    H.clear(); X.clear();
    if (to <= from) return;
    const std::size_t n2 = 2 * static_cast<std::size_t>(b);
    plan = std::make_unique<FFTPlan>(n2);
    const std::size_t parts = (to - from + b - 1) / b;
    std::vector<float> seg(n2);
    std::vector<std::complex<float>> spec(n2);
    for (std::size_t k = 0; k < parts; ++k) {
        std::fill(seg.begin(), seg.end(), 0.0f);
        for (int i = 0; i < b; ++i) {
            const std::size_t idx = from + k * b + i;
            if (idx < to) seg[i] = ir[idx];
        }
        plan->forwardReal(seg.data(), spec.data());
        H.emplace_back(spec.begin(), spec.begin() + b + 1); // Hermitian: bins 0..B suffice
    }
    X.assign(parts, std::vector<std::complex<float>>(b + 1));
    xHead = 0;
    acc.assign(n2, {});
    scratch.assign(n2, {});
    time.assign(n2, 0.0f);
}

void Convolver::Partitioned::pushInput(const float* last2B) {
    xHead = (xHead + static_cast<int>(X.size()) - 1) % static_cast<int>(X.size());
    plan->forwardReal(last2B, scratch.data());
    std::copy(scratch.begin(), scratch.begin() + block + 1, X[xHead].begin());
}

void Convolver::Partitioned::accumulate(int first, int count) {
    const int parts = static_cast<int>(H.size());
    const int last = std::min(parts, first + count);
    for (int k = first; k < last; ++k) {
        const auto& x = X[(xHead + k) % parts];
        const auto& h = H[k];
        for (int i = 0; i <= block; ++i) {
            const float xr = x[i].real(), xi = x[i].imag(), hr = h[i].real(), hi = h[i].imag();
            acc[i] += std::complex<float>{xr * hr - xi * hi, xr * hi + xi * hr}; // no __mulsc3
        }
    }
}

void Convolver::Partitioned::finish(float* outB) {
    const int n2 = 2 * block;
    for (int i = 1; i < block; ++i) acc[n2 - i] = std::conj(acc[i]);
    plan->inverseReal(acc.data(), time.data());
    std::memcpy(outB, time.data() + block, sizeof(float) * block);
    std::fill(acc.begin(), acc.end(), std::complex<float>{});
}

Convolver::Convolver(const std::vector<float>& ir, int headBlock, int tailBlock)
    : irLen(ir.size()), B(headBlock), P(tailBlock) {
    if (B < 16 || (B & (B - 1)) || P < B || (P & (P - 1))) throw std::invalid_argument("block sizes must be powers of two, P >= B");
    fir.assign(B, 0.0f);
    for (int i = 0; i < B && i < static_cast<int>(ir.size()); ++i) fir[i] = ir[i];
    std::reverse(fir.begin(), fir.end()); // so the dot product runs forward over history
    history.assign(2 * B, 0.0f);

    const std::size_t T = static_cast<std::size_t>(2 * P);
    head.init(ir, B, std::min(ir.size(), T), B);
    tail.init(ir, T, ir.size(), P);
    inHead.assign(2 * B, 0.0f);
    inTail.assign(2 * P, 0.0f);
    outHead.assign(B, 0.0f);
    outTail.assign(P, 0.0f);
    nextTail.assign(P, 0.0f);
}

void Convolver::reset() {
    std::fill(history.begin(), history.end(), 0.0f);
    std::fill(inHead.begin(), inHead.end(), 0.0f);
    std::fill(inTail.begin(), inTail.end(), 0.0f);
    std::fill(outHead.begin(), outHead.end(), 0.0f);
    std::fill(outTail.begin(), outTail.end(), 0.0f);
    for (auto* p : {&head, &tail}) {
        for (auto& x : p->X) std::fill(x.begin(), x.end(), std::complex<float>{});
        std::fill(p->acc.begin(), p->acc.end(), std::complex<float>{});
    }
    posB = posP = tailStep = 0;
    histPos = 0;
}

void Convolver::process(const float* in, float* out, int n) {
    const int slices = P / B;
    const int tailParts = static_cast<int>(tail.H.size());
    const int perSlice = (tailParts + slices - 1) / slices;

    for (int s = 0; s < n; ++s) {
        const float x = in[s];

        // 1. Direct FIR over the newest B samples (history duplicated for contiguous access).
        history[histPos] = x;
        history[histPos + B] = x;
        const float* h = &history[histPos + 1];
        float y = 0.0f;
        for (int i = 0; i < B; ++i) y += fir[i] * h[i];
        histPos = (histPos + 1) % B;

        // 2./3. Outputs of the partitioned stages computed at earlier boundaries.
        y += outHead[posB] + outTail[posP];

        inHead[B + posB] = x;
        inTail[P + posP] = x;
        out[s] = y;
        ++posB; ++posP;

        if (posB == B) {
            posB = 0;
            if (!head.empty()) {
                head.pushInput(inHead.data());
                head.accumulate(0, static_cast<int>(head.H.size()));
                head.finish(outHead.data());
            }
            std::memmove(inHead.data(), inHead.data() + B, sizeof(float) * B);

            if (!tail.empty() && tailStep < slices) {
                tail.accumulate(tailStep * perSlice, perSlice);
                ++tailStep;
            }
            if (posP == P) {
                posP = 0;
                if (!tail.empty()) {
                    tail.finish(outTail.data());
                    tail.pushInput(inTail.data());
                    tailStep = 0;
                }
                std::memmove(inTail.data(), inTail.data() + P, sizeof(float) * P);
            }
        }
    }
}

} // namespace space::render
