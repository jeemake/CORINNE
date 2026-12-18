// Offline, frame-addressable paper theatre. No network or asset discovery.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
namespace fs = std::filesystem;
constexpr int W = 1920, H = 1080, FPS = 30, N = W * H;
constexpr double tau = 6.283185307179586;
using Byte = uint8_t;
struct RGB {
    Byte r, g, b;
};
static_assert(sizeof(RGB) == 3);
using Canvas = vector<RGB>;
double sat(double x) { return clamp(x, 0., 1.); }
double ease(double t) {
    t = sat(t);
    return t * t * (3 - 2 * t);
}
double mix(double a, double b, double t) { return a + (b - a) * t; }
Byte channel(double x) { return Byte(clamp(x + .5, 0., 255.)); }
RGB mix(RGB a, RGB b, double t) {
    return {channel(mix(a.r, b.r, t)), channel(mix(a.g, b.g, t)), channel(mix(a.b, b.b, t))};
}
RGB color(const string &s) {
    if (s.size() != 6 || s.find_first_not_of("abcdefABCDEF0123456789") != string::npos)
        throw runtime_error("Expected RRGGBB");
    unsigned x = stoul(s, nullptr, 16);
    return {Byte(x >> 16), Byte(x >> 8), Byte(x)};
}
double noise(unsigned x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return (x ^ (x >> 16)) / 4294967296.;
}
template <class T> vector<T> readBlock(istream &in, int n) {
    vector<T> b(n);
    if (!in.read(reinterpret_cast<char *>(b.data()), sizeof(T) * n) || in.peek() != EOF)
        throw runtime_error("Unexpected raster size");
    return b;
}
Canvas rgb(const fs::path &p, int count) {
    ifstream f(p, ios::binary);
    if (!f)
        throw runtime_error("Cannot open " + p.string());
    return readBlock<RGB>(f, count);
}
struct Dot {
    int x, y;
    double alpha, at;
};
struct Ink {
    int w, h;
    vector<Dot> dots;
    explicit Ink(const fs::path &p) {
        ifstream f(p, ios::binary);
        string fmt;
        int maxValue;
        if (!(f >> fmt >> w >> h >> maxValue) || fmt != "P5" || w <= 0 || w > W || h <= 0 ||
            h > H || maxValue != 255 || f.get() != '\n')
            throw runtime_error("Invalid PGM " + p.string());
        auto mask = readBlock<Byte>(f, w * h);
        // Integrate the amount of ink per column to slow down at dense strokes.
        double clock = 0;
        for (int x = 0; x < w; x++) {
            double mass = 0;
            for (int y = 0; y < h; y++) {
                auto a = mask[y * w + x];
                if (!a)
                    continue;
                mass += a / 255.;
                double slant = .36 * (y - h * .5) + 6 * sin(x * .18 + y * .025);
                dots.push_back({x, y, a / 255., clock + slant});
            }
            clock += .45 + mass * .097;
        }
        if (dots.empty())
            throw runtime_error("Blank PGM " + p.string());
        for (auto &d : dots)
            d.at = (d.at + h * .26 + 8) / (clock + h * .52 + 16);
    }
    void draw(Canvas &out, double cx, int cy, RGB c, double reveal = 1, double opacity = 1) const {
        if (reveal <= 0 || opacity <= 0)
            return;
        double left = cx - w / 2.;
        int ox = int(floor(left)), oy = cy - h / 2;
        for (auto &d : dots) {
            int x = ox + d.x, y = oy + d.y;
            if (x < 0 || x >= W || y < 0 || y >= H)
                continue;
            double a = d.alpha * opacity * ease((reveal - d.at) * 120);
            if (a == 0)
                continue;
            auto &pix = out[y * W + x];
            pix = mix(pix, c, a);
        }
    }
};
struct Page {
    Canvas paper;
    int x, mark;
    string sheet;
    RGB ink, accent;
    vector<Ink> lines;
    bool signedNote;
    Page(const fs::path &dir, string spec) {
        istringstream in(spec);
        string bg, a, b, tint, signature, file;
        double strength;
        if (!(in >> bg >> x >> mark >> a >> b >> tint >> strength >> signature) ||
            !(strength >= 0 && strength <= 1) || x < 410 || x > W - 410 || mark < 100 ||
            mark > W - 100)
            throw runtime_error("Invalid layout");
        ink = color(a);
        accent = color(b);
        sheet = bg;
        RGB dye = color(tint);
        int height = 0;
        while (in >> file) {
            lines.emplace_back(dir / file);
            height += lines.back().h + 8;
            if (lines.back().w > 2 * min(x, W - x))
                throw runtime_error("Line exceeds frame");
        }
        if (lines.empty() || height > 470)
            throw runtime_error("Invalid text height");
        signedNote = signature != "-";
        if (signedNote) {
            lines.emplace_back(dir / signature);
            if (lines.back().w > 480 || lines.back().h > 146)
                throw runtime_error("Signature too large");
        }
        paper = rgb(dir / bg, N);
        // Tint the light paper fibres, retaining the pigment in painted regions.
        for (int y = 0; y < H; y++) {
            double band = .85 + .11 * cos(y * .005);
            for (int i = 0; i < W; i++) {
                auto &p = paper[y * W + i];
                double white = ease((min({p.r, p.g, p.b}) - 132) / 74.);
                double v = band + .07 * cos(i * .006 + y * .002) + .035 * (noise(i + y * W) - .5);
                double m = white * strength * v;
                p = {channel(p.r + (dye.r - 247) * m), channel(p.g + (dye.g - 239) * m),
                     channel(p.b + (dye.b - 222) * m)};
            }
        }
    }
    void write(Canvas &out, double t, double len, bool timed) const {
        int count = int(lines.size()) - signedNote;
        int total = -8, width = 0;
        for (int i = 0; i < count; i++) {
            total += lines[i].h + 8;
            width += lines[i].w;
        }
        double fade = ease((len - .65 - t) / .64);
        double travel = min(3.05, 1. + width / 1290.);
        double start = timed ? .92 : 1.15;
        double signatureTime = timed ? .63 : .79;
        if (timed) {
            // Keep the completed note on screen for at least 2.7 seconds
            // before the fade. Reserve the signature time inside that hold.
            travel = min(.72 + width / 1650., len - 1.29 - 2.7 - start - .06 * (count - 1));
            if (travel <= 0)
                throw runtime_error("Too many lines for this duration");
        }
        int top = (signedNote ? 554 : 592) - total / 2;
        for (int i = 0; i < count; i++) {
            const Ink &row = lines[i];
            double segment = travel * row.w / width;
            double u = sat((t - start) / segment);
            row.draw(out, x, top + row.h / 2, ink, .55 * u + .45 * ease(u), fade);
            top += row.h + 8;
            start += segment + .06;
        }
        if (signedNote) {
            auto &sign = lines.back();
            int cy = min(844, max(755, top + sign.h / 2 + 13));
            sign.draw(out, x + 156, cy, accent, ease((t - start - .16) / signatureTime), fade);
        }
    }
};
// A curved slip of paper consists of two folded, tapered half surfaces.
// Rotate it in space, project through a long lens and shade each small facet.
struct V {
    double x, y, z;
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V cross(V b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
    double norm() const { return sqrt(x * x + y * y + z * z); }
};
void facet(Canvas &out, V a, V b, V c, RGB dye) {
    V n = (b - a).cross(c - a);
    double mag = n.norm();
    if (mag < .001 || abs(n.z) < .005)
        return;
    double light = (-.41 * n.x - .49 * n.y + .77 * n.z) / mag;
    RGB shade = mix(dye, {255, 247, 225}, sat((light - .35) * .69));
    shade = mix(shade, {74, 21, 39}, sat(.58 - light) * .34);
    for (int y = max(0, int(floor(min({a.y, b.y, c.y}))));
         y <= min(H - 1, int(max({a.y, b.y, c.y}))); y++)
        for (int x = max(0, int(floor(min({a.x, b.x, c.x}))));
             x <= min(W - 1, int(max({a.x, b.x, c.x}))); x++) {
            V p{x + .5, y + .5, 0};
            if ((b - a).cross(p - a).z * n.z < 0 || (c - b).cross(p - b).z * n.z < 0 ||
                (a - c).cross(p - c).z * n.z < 0)
                continue;
            out[y * W + x] = mix(shade, {255, 246, 217}, .067 * noise(x + W * y));
        }
}
void petal(Canvas &out, double phase, double x, double y, double size, double angle, RGB c) {
    double pitch = .45 * sin(phase), roll = .68 * cos(phase + .6), yaw = angle + .39 * sin(phase);
    double lift = 24 + 13 * cos(phase);
    x += 27 * cos(phase);
    y += 22 * sin(phase * 2.);
    auto surface = [&](double t, double side) {
        double u = size * t, v = size * .365 * side * sin((t + 1) * tau / 4);
        double z = size * (.26 * t * t + .21 * abs(side) * (1 - t * t));
        double r = cos(roll) * v - sin(roll) * z;
        z = sin(roll) * v + cos(roll) * z;
        double q = cos(pitch) * u + sin(pitch) * z;
        z = cos(pitch) * z - sin(pitch) * u + lift;
        double k = 1000 / (1000 - z);
        return V{x + k * (cos(yaw) * q - sin(yaw) * r), y + k * (sin(yaw) * q + cos(yaw) * r), z};
    };
    double rad = size * 1.6;
    for (int j = max(0, int(y - rad)); j < min(H, int(y + rad)); j++)
        for (int i = max(0, int(x - rad)); i < min(W, int(x + rad)); i++) {
            double dx = i - x - lift * .29, dy = j - y - lift * .53;
            double u = (dx * cos(yaw) + dy * sin(yaw)) / (size * .66);
            double v = (dy * cos(yaw) - dx * sin(yaw)) / (size * .25 + lift * .18);
            RGB &p = out[j * W + i];
            p = mix(p, {56, 33, 61}, .19 * exp(-u * u - v * v));
        }
    for (int j = -1; j < 1; j++)
        for (int i = 0; i < 22; i++) {
            double u = i / 11. - 1, v = (i + 1) / 11. - 1;
            V a = surface(u, j), b = surface(v, j), d = surface(u, j + 1), e = surface(v, j + 1);
            facet(out, a, b, e, c);
            facet(out, a, e, d, c);
        }
}
struct Film {
    Ink title, stroke;
    Canvas logo;
    vector<Page> pages;
    vector<Byte> fibre;
    vector<int> cuts;
    Film(const fs::path &dir, int frames)
        : title(dir / "title.pgm"), stroke(dir / "stroke.pgm"),
          logo(rgb(dir / "logo.rgb", 188 * 53)), fibre(N) {
        if (title.w > 820 || title.h > 210 || stroke.w > 340 || stroke.h > 50)
            throw runtime_error("Title exceeds safe area");
        ifstream story(dir / "story");
        string line;
        while (getline(story, line))
            if (!line.empty() && line.front() != '#') {
                if (pages.size() >= 32)
                    throw runtime_error("Too many pages");
                pages.emplace_back(dir, line);
            }
        if (pages.empty())
            throw runtime_error("Missing or empty story");
        // Optional, integer frame counts avoid accumulating timecode drift.
        if (fs::exists(dir / "timing")) {
            ifstream durations(dir / "timing");
            int used = 0;
            for (size_t i = 0; i < pages.size(); ++i) {
                int count;
                if (!(durations >> count) || count < FPS * 6 || count > frames - used)
                    throw runtime_error("Invalid page duration");
                used += count;
                cuts.push_back(used);
            }
            string extra;
            if (used != frames || durations >> extra)
                throw runtime_error("Timing must match the story and total duration");
        }
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                int i = x + y * W;
                // Anisotropic water blooms with successively finer edges.
                auto layer = [x, y](int span) {
                    double a = (x + .3 * y) / span, b = 1.26 * y / span;
                    int col = int(a), row = int(b);
                    unsigned seed = unsigned(col + row * W + span * N);
                    double dx = ease(a - col), dy = ease(b - row);
                    return mix(mix(noise(seed), noise(seed + 1), dx),
                               mix(noise(seed + W), noise(seed + W + 1), dx), dy) -
                           .5;
                };
                double wash = .33 * layer(216) + .16 * layer(86) + .094 * layer(31) +
                              .05 * layer(13) + .032 * layer(5) + .022 * (noise(i) - .5);
                fibre[i] = channel(34 + 173. * x / W + 14. * y / H + 182 * wash);
            }
    }
    void render(Canvas &out, int index, int frames) const {
        double time = ((index + 24) % frames) / double(frames);
        double pos = time * pages.size(), len = frames / double(FPS) / pages.size();
        int n = int(pos);
        double local = (pos - n) * len;
        if (!cuts.empty()) {
            int tick = (index + 24) % frames;
            n = int(upper_bound(cuts.begin(), cuts.end(), tick) - cuts.begin());
            int first = n ? cuts[n - 1] : 0;
            len = (cuts[n] - first) / double(FPS);
            local = (tick - first) / double(FPS);
        }
        const Page &page = pages[n];
        constexpr double overlap = .80;
        bool beginning = local < overlap;
        int left = (n + int(pages.size()) - int(beginning)) % pages.size();
        const Page &a = pages[left];
        const Page &b = pages[(left + 1) % pages.size()];
        double u = sat(.5 + (local - (beginning ? 0. : len)) / (2 * overlap));
        double f = ease(u);
        if (u >= 1 || u <= 0)
            out = page.paper;
        else {
            // A textured wash travels across the sheet. At either end it reaches
            // an exact copy of the neighbouring page, also over the loop seam.
            bool changing = a.sheet != b.sheet;
            array<int, 256> alpha{};
            for (int j = 0; j < 256; j++) {
                double d = (left % 2 ? j : 255 - j) / 255.;
                if (a.x == b.x)
                    d = .26 + .48 * d;
                alpha[j] = int(256 * ease((u - .56 * d) / .44) + .5);
            }
            for (int i = 0; i < N; i++) {
                int k = alpha[fibre[i]];
                RGB p = a.paper[i], q = b.paper[i];
                auto blend = [k](int c, int d) { return Byte((c * (256 - k) + d * k + 128) >> 8); };
                if (changing && k > 0 && k < 256) {
                    int coverage = min(256, (256 - abs(2 * k - 256)) * 5 / 4);
                    RGB source = k < 128 ? p : q;
                    int paper = 245 + int((unsigned(i) * 2654435761u) >> 29) - 4;
                    auto wash = [coverage](int old, int white) {
                        return Byte((old * (256 - coverage) + white * coverage + 128) >> 8);
                    };
                    out[i] = {wash(source.r, paper), wash(source.g, paper - 9),
                              wash(source.b, paper - 18)};
                } else
                    out[i] = {blend(p.r, q.r), blend(p.g, q.g), blend(p.b, q.b)};
            }
        }
        double cx = mix(a.x, b.x, f);
        RGB pen = mix(a.ink, b.ink, f);
        RGB accent = mix(a.accent, b.accent, f);
        double phase = tau * time;
        petal(out, phase * 5, 119, 106, 45, -.57, {233, 110, 91});
        petal(out, phase * 4 + 2, 185, 75, 25, -.35, {225, 156, 72});
        petal(out, phase * 3 + 1, 1804, 961, 41, -.92, {223, 107, 103});
        petal(out, phase * 5 + 4, 1745, 1002, 25, .46, {184, 116, 148});
        double center =
            mix(1. - min(1., abs(a.x - 960) / 420.), 1. - min(1., abs(b.x - 960) / 420.), f);
        if (center > 0) {
            // More folded paper is visible on the empty outer edges of a letter.
            petal(out, phase * 4 + 2, -102 + center * 285, 835, 60, .71, {76, 146, 144});
            petal(out, phase * 3 + 3, 2050 - center * 351, 260, 69, -.59, {211, 99, 103});
            petal(out, phase * 6 + 2, 2020 - center * 272, 336, 32, .52, {226, 154, 95});
        }
        title.draw(out, cx, 213, pen);
        stroke.draw(out, cx + 32, 336, mix(accent, {255, 144, 35}, .56), ease((local - .8) / .98),
                    ease((len - local) / .52));
        page.write(out, local, len, !cuts.empty());
        int lx = int(mix(a.mark, b.mark, f)) - 94;
        for (int y = 0; y < 53; y++)
            for (int x = 0; x < 188; x++) {
                RGB s = logo[y * 188 + x];
                auto &p = out[(969 + y) * W + lx + x];
                bool green = s.g > s.r * 1.22 + 2;
                p = mix(p, green ? RGB{102, 151, 45} : pen, sat(s.g / (green ? 188. : 254.)));
            }
    }
};
int main(int argc, char **argv) try {
    if (argc < 3 || argc > 4)
        throw runtime_error("Usage: film ASSET_DIR SECONDS [FRAME]");
    int seconds = stoi(argv[2]);
    if (seconds < 6 || seconds > 3600)
        throw runtime_error("Duration outside 6..3600 seconds");
    int frames = seconds * FPS;
    Film film(argv[1], frames);
    if (seconds < 6 * int(film.pages.size()))
        throw runtime_error("Allow at least 6 seconds per page");
    int first = argc == 4 ? stoi(argv[3]) : 0;
    if (first < 0 || first > frames)
        throw runtime_error("Invalid frame");
    int end = argc == 4 ? first + 1 : frames;
    Canvas out(N);
    ios::sync_with_stdio(false);
    for (int i = first; i < end; i++) {
        film.render(out, i, frames);
        cout.write(reinterpret_cast<const char *>(out.data()), N * 3);
        if (!cout)
            throw runtime_error("Video pipe closed");
    }
    cout.flush();
    return cout ? 0 : 1;
} catch (const exception &e) {
    cerr << "film: " << e.what() << '\n';
    return 1;
}
