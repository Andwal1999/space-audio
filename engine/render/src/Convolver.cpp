#include "space/render/Convolver.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>

namespace space::render {

namespace {
inline void cmulAdd(std::complex<float>& acc, const std::complex<float>& x, const std::complex<float>& h) {
    const float xr = x.real(), xi = x.imag(), hr = h.real(), hi = h.imag();
    acc = {acc.real() + xr * hr - xi * hi, acc.imag() + xr * hi + xi * hr}; // no __mulsc3
}
inline std::complex<float> cmul(const std::complex<float>& x, const std::complex<float>& h) {
    const float xr = x.real(), xi = x.imag(), hr = h.real(), hi = h.imag();
    return {xr * hr - xi * hi, xr * hi + xi * hr};
}
} // namespace

// ---------------------------------------------------------------------------------------------
// Head stage: partition B, computed at every B boundary.

void Convolver::Head::init(const std::vector<float>& ir, std::size_t from, std::size_t to, int b) {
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

void Convolver::Head::pushInput(const float* last2B) {
    xHead = (xHead + static_cast<int>(X.size()) - 1) % static_cast<int>(X.size());
    plan->forwardReal(last2B, scratch.data());
    std::copy(scratch.begin(), scratch.begin() + block + 1, X[xHead].begin());
}

void Convolver::Head::computeOutput(float* outB) {
    const int parts = static_cast<int>(H.size());
    for (int k = 0; k < parts; ++k) {
        const auto& x = X[(xHead + k) % parts];
        const auto& h = H[k];
        for (int i = 0; i <= block; ++i) cmulAdd(acc[i], x[i], h[i]);
    }
    const int n2 = 2 * block;
    for (int i = 1; i < block; ++i) acc[n2 - i] = std::conj(acc[i]);
    plan->inverseReal(acc.data(), time.data());
    std::memcpy(outB, time.data() + block, sizeof(float) * block);
    std::fill(acc.begin(), acc.end(), std::complex<float>{});
}

// ---------------------------------------------------------------------------------------------
// Spread stage: partition S, its work for one input window is cut into steps run every kTick samples.
//
// Window m = the 2S input samples before boundary t_m. Overlap-save with partition k (taps
// [2S + kS, 2S + (k+1)S)) applied to window m-k gives output samples [t_m + S, t_m + 2S). The job
// for window m runs during period m (S samples, S/kTick ticks) and its S output samples are
// played during period m+1, i.e. exactly in time: the stage adds no latency.

struct Convolver::Spread {
    enum Phase { Idle, Load, Fft, Store, Mac, Conj, Bitrev, Ifft, Out, Done };

    int S = 0;
    std::size_t N = 0, parts = 0, bins = 0;
    FFTPlan plan;
    std::vector<std::complex<float>> H, X; // parts * bins each (flat)
    std::size_t xHead = 0;
    std::vector<float> blk[3];            // input blocks (rotating): window = blk[prev] ++ blk[cur]
    int cur = 0, prev = 2;
    int fill = 0;                          // position inside the current period
    std::vector<std::complex<float>> work, acc;
    std::vector<float> outPlay, outNext;
    std::size_t perTick = 0;

    // job state
    Phase phase = Idle;
    int wOld = 0, wNew = 0;                // window blocks of the running job
    std::size_t idx = 0, macK = 0;
    FFTPlan::Cursor fc;

    Spread(const std::vector<float>& ir, std::size_t from, std::size_t to, int s)
        : S(s), N(2 * static_cast<std::size_t>(s)), plan(2 * static_cast<std::size_t>(s)) {
        parts = (to - from + S - 1) / S;
        bins = static_cast<std::size_t>(S) + 1;
        H.assign(parts * bins, {});
        X.assign(parts * bins, {});
        std::vector<float> seg(N);
        std::vector<std::complex<float>> spec(N);
        for (std::size_t k = 0; k < parts; ++k) {
            std::fill(seg.begin(), seg.end(), 0.0f);
            for (int i = 0; i < S; ++i) {
                const std::size_t j = from + k * S + static_cast<std::size_t>(i);
                if (j < to) seg[static_cast<std::size_t>(i)] = ir[j];
            }
            plan.forwardReal(seg.data(), spec.data());
            std::copy(spec.begin(), spec.begin() + static_cast<std::ptrdiff_t>(bins), H.begin() + static_cast<std::ptrdiff_t>(k * bins));
        }
        for (auto& b : blk) b.assign(static_cast<std::size_t>(S), 0.0f);
        work.assign(N, {});
        acc.assign(N, {});
        outPlay.assign(static_cast<std::size_t>(S), 0.0f);
        outNext.assign(static_cast<std::size_t>(S), 0.0f);
        const std::size_t L = plan.log2Size();
        const std::size_t units = N + (N / 2) * L + bins + parts * bins + bins + N + (N / 2) * L + static_cast<std::size_t>(S);
        const std::size_t ticks = static_cast<std::size_t>(S / kTick);
        perTick = units / ticks + 64;
    }

    void reset() {
        std::fill(X.begin(), X.end(), std::complex<float>{});
        for (auto& b : blk) std::fill(b.begin(), b.end(), 0.0f);
        std::fill(outPlay.begin(), outPlay.end(), 0.0f);
        std::fill(outNext.begin(), outNext.end(), 0.0f);
        xHead = 0; cur = 0; prev = 2; fill = 0;
        phase = Idle;
    }

    float output() const { return outPlay[static_cast<std::size_t>(fill)]; }

    void push(const float* x, int len, bool light) {
        std::memcpy(&blk[cur][static_cast<std::size_t>(fill)], x, sizeof(float) * static_cast<std::size_t>(len));
        fill += len;
        if (fill < S) return;
        fill = 0;
        if (phase != Idle && phase != Done) run(static_cast<std::size_t>(-1)); // safety: never late
        std::swap(outPlay, outNext);
        wOld = prev; wNew = cur;
        prev = cur;
        cur = 3 - wOld - wNew;                  // the block not in the window
        startJob();
        if (light) {
            // Priming: only the frequency-domain delay line matters for older input.
            while (phase < Mac) run(static_cast<std::size_t>(-1) / 4, Mac);
            phase = Idle;
        }
    }

    void startJob() { phase = Load; idx = 0; }

    void tick() { if (phase != Idle && phase != Done) run(perTick); }

    /** Run up to `budget` units of the job (stops early at phase `stopAt`). */
    void run(std::size_t budget, Phase stopAt = Done) {
        while (budget > 0 && phase != Done && phase != Idle && phase != stopAt) {
            switch (phase) {
                case Load: {
                    const std::size_t end = std::min(N, idx + budget);
                    const float* a = blk[wOld].data();
                    const float* b = blk[wNew].data();
                    const auto s = static_cast<std::size_t>(S);
                    for (std::size_t i = idx; i < end; ++i) work[plan.bitReversed(i)] = {i < s ? a[i] : b[i - s], 0.0f};
                    budget -= end - idx;
                    idx = end;
                    if (idx == N) { phase = Fft; fc = {}; }
                    break;
                }
                case Fft:
                case Ifft: {
                    auto& buf = phase == Fft ? work : acc;
                    budget -= plan.runButterflies(buf.data(), phase == Ifft, fc, budget);
                    if (fc.done(N)) { idx = 0; phase = phase == Fft ? Store : Out; }
                    break;
                }
                case Store: {
                    if (idx == 0) xHead = (xHead + parts - 1) % parts;
                    const std::size_t end = std::min(bins, idx + budget);
                    std::copy(work.begin() + static_cast<std::ptrdiff_t>(idx), work.begin() + static_cast<std::ptrdiff_t>(end),
                              X.begin() + static_cast<std::ptrdiff_t>(xHead * bins + idx));
                    budget -= end - idx;
                    idx = end;
                    if (idx == bins) { phase = Mac; macK = 0; idx = 0; }
                    break;
                }
                case Mac: {
                    const std::complex<float>* x = &X[((xHead + macK) % parts) * bins];
                    const std::complex<float>* h = &H[macK * bins];
                    const std::size_t end = std::min(bins, idx + budget);
                    if (macK == 0) for (std::size_t i = idx; i < end; ++i) acc[i] = cmul(x[i], h[i]);
                    else for (std::size_t i = idx; i < end; ++i) cmulAdd(acc[i], x[i], h[i]);
                    budget -= end - idx;
                    idx = end;
                    if (idx == bins) { idx = 0; if (++macK == parts) phase = Conj; }
                    break;
                }
                case Conj: {
                    if (idx == 0) idx = 1;
                    const std::size_t end = std::min(static_cast<std::size_t>(S), idx + budget);
                    for (std::size_t i = idx; i < end; ++i) acc[N - i] = std::conj(acc[i]);
                    budget -= std::min(budget, end - idx + (end == static_cast<std::size_t>(S) ? 1 : 0));
                    idx = end;
                    if (idx == static_cast<std::size_t>(S)) { phase = Bitrev; idx = 0; }
                    break;
                }
                case Bitrev: {
                    const std::size_t end = std::min(N, idx + budget);
                    for (std::size_t i = idx; i < end; ++i) {
                        const std::size_t r = plan.bitReversed(i);
                        if (i < r) std::swap(acc[i], acc[r]);
                    }
                    budget -= end - idx;
                    idx = end;
                    if (idx == N) { phase = Ifft; fc = {}; }
                    break;
                }
                case Out: {
                    const float scale = 1.0f / static_cast<float>(N);
                    const std::size_t end = std::min(static_cast<std::size_t>(S), idx + budget);
                    for (std::size_t i = idx; i < end; ++i) outNext[i] = acc[static_cast<std::size_t>(S) + i].real() * scale;
                    budget -= end - idx;
                    idx = end;
                    if (idx == static_cast<std::size_t>(S)) phase = Done;
                    break;
                }
                default: return;
            }
        }
    }
};

// ---------------------------------------------------------------------------------------------

Convolver::Convolver(const std::vector<float>& ir, int headBlock, int maxBlock) : irLen(ir.size()), B(headBlock) {
    if (B < 16 || (B & (B - 1)) || maxBlock < B || (maxBlock & (maxBlock - 1)) || maxBlock < kTick)
        throw std::invalid_argument("block sizes must be powers of two, largest partition >= head block");
    fir.assign(static_cast<std::size_t>(B), 0.0f);
    for (int i = 0; i < B && i < static_cast<int>(ir.size()); ++i) fir[static_cast<std::size_t>(i)] = ir[static_cast<std::size_t>(i)];
    std::reverse(fir.begin(), fir.end()); // so the dot product runs forward over history
    history.assign(2 * static_cast<std::size_t>(B), 0.0f);

    // Stage sizes 1024, 8192, 65536 ... capped at maxBlock (the last one may grow by less than 8x).
    // Stage S covers taps [2S, 2 S_next); a stage exists only if the IR reaches its first tap.
    std::vector<int> sizes;
    const int first = std::max(B, std::min(1024, maxBlock));
    for (long s = first; 2 * s < static_cast<long>(ir.size()); s = std::min<long>(s * 8, maxBlock)) {
        sizes.push_back(static_cast<int>(s));
        if (s == maxBlock) break;
    }
    const std::size_t headEnd = 2 * static_cast<std::size_t>(sizes.empty() ? std::max(first, maxBlock) : sizes.front());
    head.init(ir, static_cast<std::size_t>(B), std::min(ir.size(), headEnd), B);
    for (std::size_t k = 0; k < sizes.size(); ++k) {
        const std::size_t from = 2 * static_cast<std::size_t>(sizes[k]);
        const std::size_t to = k + 1 < sizes.size() ? std::min(ir.size(), 2 * static_cast<std::size_t>(sizes[k + 1])) : ir.size();
        stages.push_back(std::make_unique<Spread>(ir, from, to, sizes[k]));
    }
    inHead.assign(2 * static_cast<std::size_t>(B), 0.0f);
    outHead.assign(static_cast<std::size_t>(B), 0.0f);
}

Convolver::~Convolver() = default;

void Convolver::reset() {
    std::fill(history.begin(), history.end(), 0.0f);
    std::fill(inHead.begin(), inHead.end(), 0.0f);
    std::fill(outHead.begin(), outHead.end(), 0.0f);
    for (auto& x : head.X) std::fill(x.begin(), x.end(), std::complex<float>{});
    std::fill(head.acc.begin(), head.acc.end(), std::complex<float>{});
    for (auto& s : stages) s->reset();
    posB = 0;
    histPos = 0;
    clock = 0;
}

void Convolver::runSegment(const float* input, float* out, int len, bool light) {
    // A segment never crosses a head-block boundary or a tick (stage boundaries are head-block
    // boundaries), so every buffer below is contiguous for `len` (<= kTick) samples.
    const auto L = static_cast<std::size_t>(len);
    std::array<float, kTick> local; // in and out may alias
    std::memcpy(local.data(), input, sizeof(float) * L);
    const float* in = local.data();
    for (int s = 0; s < len; ++s) {
        const float x = in[s];
        history[static_cast<std::size_t>(histPos)] = x;
        history[static_cast<std::size_t>(histPos + B)] = x;
        if (!light) {
            // Direct FIR over the newest B samples (history duplicated for contiguous access).
            const float* h = &history[static_cast<std::size_t>(histPos + 1)];
            const float* f = fir.data();
            float a0 = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, a4 = 0.0f, a5 = 0.0f, a6 = 0.0f, a7 = 0.0f;
            for (int i = 0; i < B; i += 8) {
                a0 += f[i] * h[i]; a1 += f[i + 1] * h[i + 1]; a2 += f[i + 2] * h[i + 2]; a3 += f[i + 3] * h[i + 3];
                a4 += f[i + 4] * h[i + 4]; a5 += f[i + 5] * h[i + 5]; a6 += f[i + 6] * h[i + 6]; a7 += f[i + 7] * h[i + 7];
            }
            out[s] = ((a0 + a1) + (a2 + a3)) + ((a4 + a5) + (a6 + a7));
        }
        if (++histPos == B) histPos = 0;
    }
    if (!light) {
        // Outputs of the partitioned stages computed earlier.
        const float* oh = &outHead[static_cast<std::size_t>(posB)];
        for (std::size_t s = 0; s < L; ++s) out[s] += oh[s];
        for (auto& st : stages) {
            const float* o = &st->outPlay[static_cast<std::size_t>(st->fill)];
            for (std::size_t s = 0; s < L; ++s) out[s] += o[s];
        }
    }
    std::memcpy(&inHead[static_cast<std::size_t>(B + posB)], in, sizeof(float) * L);
    posB += len;
    if (posB == B) {
        posB = 0;
        if (!head.empty()) {
            head.pushInput(inHead.data());
            if (!light) head.computeOutput(outHead.data());
        }
        std::memmove(inHead.data(), inHead.data() + B, sizeof(float) * static_cast<std::size_t>(B));
    }
    for (auto& st : stages) st->push(in, len, light);
    clock += L;
    if ((clock % kTick) == 0 && !light)
        for (auto& st : stages) st->tick();
}

void Convolver::process(const float* in, float* out, int n) {
    int done = 0;
    while (done < n) {
        const int toTick = kTick - static_cast<int>(clock % kTick);
        const int len = std::min({n - done, B - posB, toTick});
        runSegment(in + done, out + done, len, false);
        done += len;
    }
}

std::size_t Convolver::primeFullLength() const {
    std::size_t s = 2 * static_cast<std::size_t>(B);
    for (const auto& st : stages) s = std::max(s, 2 * static_cast<std::size_t>(st->S));
    return s + 2 * static_cast<std::size_t>(B) + 2 * static_cast<std::size_t>(kTick);
}

std::size_t Convolver::primeLength() const { return irLen + primeFullLength(); }

void Convolver::prime(const float* in, std::size_t n) {
    const std::size_t full = std::min(n, primeFullLength());
    std::array<float, kTick> scratch{};
    std::size_t done = 0;
    while (done < n) {
        const bool light = done < n - full;
        const std::size_t limit = light ? n - full - done : n - done;
        const int toTick = kTick - static_cast<int>(clock % kTick);
        const int len = static_cast<int>(std::min<std::size_t>(limit, static_cast<std::size_t>(std::min(B - posB, toTick))));
        runSegment(in + done, scratch.data(), len, light);
        done += static_cast<std::size_t>(len);
    }
}

} // namespace space::render
