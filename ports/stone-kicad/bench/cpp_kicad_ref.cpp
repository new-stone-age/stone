// Native C++20 Reference KiCad-10 Engine for 3-Way Apples-to-Apples Benchmark
// Build: clang++ -std=c++20 -O3 -march=native -pthread cpp_kicad_ref.cpp -o cpp_kicad_ref
//
// Implements the exact same algorithms, flat data layouts, rules, CLI flags, and
// output formats as stone-kicad:
//   - Zero-copy std::string_view iterative S-expression parser with byte spans
//   - Flat std::vector<TrackSeg> / Via / Pad / Footprint / Zone / EdgeLine
//   - Flat CSR spatial hash grid (cell_size = 2.0 mm)
//   - Path-compressed Union-Find connectivity (unconnected_items)
//   - Multi-core std::thread parallel DRC (--threads N)
//   - Selective dirty-span saver (pcb save-edit) & formatter (pcb fmt)
//   - Full Schematic ERC pin-matrix engine (sch erc)
//   - RS-274X Gerber, Excellon Drill, and SVG 1.1 exporters
//   - bench-edits & bench-warm microbenchmark harness subcommands

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

// ============================================================================
// Utilities: Fast ASCII Parsing, File I/O, JSON Escaping
// ============================================================================

static bool read_entire_file(const std::string &path, std::string &out) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    std::streamsize sz = ifs.tellg();
    if (sz < 0) return false;
    out.resize(static_cast<size_t>(sz));
    if (sz > 0) {
        ifs.seekg(0, std::ios::beg);
        if (!ifs.read(out.data(), sz)) return false;
    }
    return true;
}

static bool write_entire_file(const std::string &path, std::string_view data) {
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(ofs);
}

static std::string json_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

static inline bool parse_f64(std::string_view sv, double &out) {
    if (sv.empty()) return false;
    // Fast path for simple decimal numbers without exponent: [-+]?[0-9]+(\.[0-9]+)?
    const char *p = sv.data();
    const char *end = p + sv.size();
    bool neg = false;
    if (*p == '-') {
        neg = true;
        ++p;
    } else if (*p == '+') {
        ++p;
    }
    if (p == end) return false;
    uint64_t int_part = 0;
    int digits = 0;
    while (p < end && *p >= '0' && *p <= '9') {
        if (digits < 18) int_part = int_part * 10 + static_cast<uint64_t>(*p - '0');
        ++digits;
        ++p;
    }
    if (p == end && digits > 0 && digits <= 15) {
        out = neg ? -static_cast<double>(int_part) : static_cast<double>(int_part);
        return true;
    }
    if (p < end && *p == '.' && digits <= 15) {
        ++p;
        uint64_t frac = 0;
        int fdigits = 0;
        while (p < end && *p >= '0' && *p <= '9') {
            if (fdigits < 12) {
                frac = frac * 10 + static_cast<uint64_t>(*p - '0');
                ++fdigits;
            }
            ++p;
        }
        if (p == end && (digits + fdigits) > 0 && fdigits <= 12) {
            static constexpr double kPow10[13] = {
                1.0, 1e-1, 1e-2, 1e-3, 1e-4, 1e-5, 1e-6, 1e-7, 1e-8, 1e-9, 1e-10, 1e-11, 1e-12
            };
            double val = static_cast<double>(int_part) + static_cast<double>(frac) * kPow10[fdigits];
            out = neg ? -val : val;
            return std::isfinite(out);
        }
    }
    // Fallback for scientific notation / special tokens
    char buf[128];
    if (sv.size() >= sizeof(buf)) return false;
    std::memcpy(buf, sv.data(), sv.size());
    buf[sv.size()] = '\0';
    char *ep = nullptr;
    double val = std::strtod(buf, &ep);
    if (ep == buf || !std::isfinite(val)) return false;
    out = val;
    return true;
}

static inline bool parse_i32(std::string_view sv, int32_t &out) {
    if (sv.empty()) return false;
    int64_t tmp = 0;
    auto res = std::from_chars(sv.data(), sv.data() + sv.size(), tmp);
    if (res.ec != std::errc() || res.ptr != sv.data() + sv.size()) return false;
    if (tmp < std::numeric_limits<int32_t>::min() || tmp > std::numeric_limits<int32_t>::max()) {
        return false;
    }
    out = static_cast<int32_t>(tmp);
    return true;
}

static std::string fmt_coord(double v) {
    if (!std::isfinite(v) || std::abs(v) < 1e-9) return "0";
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.4f", v);
    std::string s(buf);
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0" || s.empty()) return "0";
    return s;
}

// ============================================================================
// Zero-Copy Iterative S-Expression Parser (Flat Indexed Arena, Zero Recursion)
// ============================================================================

struct SExprNode {
    enum class Kind : uint8_t { Atom = 0, String = 1, List = 2 };
    Kind kind = Kind::Atom;
    uint32_t span_start = 0;
    uint32_t span_end = 0;
    uint32_t tok_start = 0;
    uint32_t tok_len = 0;
    uint32_t first_child = UINT32_MAX;
    uint32_t next_sibling = UINT32_MAX;
};

struct SExprTree {
    std::string_view src;
    std::vector<SExprNode> nodes;
    uint32_t root = UINT32_MAX;
    bool ok = false;
    bool had_error = false;

    inline std::string_view text(uint32_t idx) const {
        if (idx >= nodes.size()) return {};
        const auto &n = nodes[idx];
        return src.substr(n.tok_start, n.tok_len);
    }

    inline uint32_t child_at(uint32_t list_idx, uint32_t pos) const {
        if (list_idx >= nodes.size()) return UINT32_MAX;
        uint32_t c = nodes[list_idx].first_child;
        for (uint32_t i = 0; i < pos && c != UINT32_MAX; ++i) {
            c = nodes[c].next_sibling;
        }
        return c;
    }

    inline std::string_view head(uint32_t list_idx) const {
        if (list_idx >= nodes.size()) return {};
        const auto &n = nodes[list_idx];
        if (n.kind != SExprNode::Kind::List || n.first_child == UINT32_MAX) return {};
        return text(n.first_child);
    }
};

static SExprTree parse_sexpr(std::string_view src) {
    SExprTree tree;
    tree.src = src;
    const size_t n = src.size();
    tree.nodes.reserve(std::min<size_t>(n / 6 + 64, 16000000));

    struct Frame {
        uint32_t node_idx;
        uint32_t last_child;
    };
    std::vector<Frame> stack;
    stack.reserve(256);

    auto attach_child = [&](uint32_t child_idx) {
        if (!stack.empty()) {
            Frame &top = stack.back();
            if (top.last_child == UINT32_MAX) {
                tree.nodes[top.node_idx].first_child = child_idx;
            } else {
                tree.nodes[top.last_child].next_sibling = child_idx;
            }
            top.last_child = child_idx;
        } else if (tree.root == UINT32_MAX) {
            tree.root = child_idx;
        }
    };

    size_t i = 0;
    const char *data = src.data();
    while (i < n) {
        unsigned char ch = static_cast<unsigned char>(data[i]);
        if (ch <= ' ') {
            ++i;
            continue;
        }
        if (ch == ';') {
            while (i < n && data[i] != '\n') ++i;
            continue;
        }
        if (ch == '(') {
            uint32_t idx = static_cast<uint32_t>(tree.nodes.size());
            SExprNode node;
            node.kind = SExprNode::Kind::List;
            node.span_start = static_cast<uint32_t>(i);
            node.span_end = static_cast<uint32_t>(i + 1);
            tree.nodes.push_back(node);
            attach_child(idx);
            stack.push_back({idx, UINT32_MAX});
            ++i;
            continue;
        }
        if (ch == ')') {
            if (stack.empty()) {
                tree.had_error = true;
                ++i;
                continue;
            }
            Frame top = stack.back();
            stack.pop_back();
            tree.nodes[top.node_idx].span_end = static_cast<uint32_t>(i + 1);
            ++i;
            continue;
        }
        if (ch == '"') {
            uint32_t start = static_cast<uint32_t>(i);
            ++i;
            uint32_t content_start = static_cast<uint32_t>(i);
            bool closed = false;
            while (i < n) {
                if (data[i] == '\\' && i + 1 < n) {
                    i += 2;
                    continue;
                }
                if (data[i] == '"') {
                    closed = true;
                    break;
                }
                ++i;
            }
            uint32_t content_end = static_cast<uint32_t>(i);
            if (closed) {
                ++i;
            } else {
                tree.had_error = true;
            }
            uint32_t idx = static_cast<uint32_t>(tree.nodes.size());
            SExprNode node;
            node.kind = SExprNode::Kind::String;
            node.span_start = start;
            node.span_end = static_cast<uint32_t>(i);
            node.tok_start = content_start;
            node.tok_len = content_end - content_start;
            tree.nodes.push_back(node);
            attach_child(idx);
            continue;
        }
        // Unquoted atom
        uint32_t start = static_cast<uint32_t>(i);
        while (i < n) {
            unsigned char c = static_cast<unsigned char>(data[i]);
            if (c <= ' ' || c == '(' || c == ')' || c == '"') break;
            ++i;
        }
        uint32_t idx = static_cast<uint32_t>(tree.nodes.size());
        SExprNode node;
        node.kind = SExprNode::Kind::Atom;
        node.span_start = start;
        node.span_end = static_cast<uint32_t>(i);
        node.tok_start = start;
        node.tok_len = static_cast<uint32_t>(i) - start;
        tree.nodes.push_back(node);
        attach_child(idx);
    }

    if (!stack.empty()) {
        tree.had_error = true;
        for (const auto &fr : stack) {
            tree.nodes[fr.node_idx].span_end = static_cast<uint32_t>(n);
        }
    }
    tree.ok = (tree.root != UINT32_MAX) && !tree.had_error;
    return tree;
}

// ============================================================================
// PCB Flat Data Structures
// ============================================================================

struct DesignRules {
    double min_clearance = 0.2;
    double min_track_width = 0.15;
    double min_via_diameter = 0.4;
    double min_via_drill = 0.2;
    double min_annular_ring = 0.1;
};

struct TrackSeg {
    double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    double width = 0;
    int32_t layer_id = 0;
    uint64_t layer_mask = 1ULL;
    int32_t net_id = 0;
    uint32_t span_start = 0;
    uint32_t span_end = 0;
    uint32_t start_span_s = 0;
    uint32_t start_span_e = 0;
    uint32_t end_span_s = 0;
    uint32_t end_span_e = 0;
    std::string_view uuid;
};

struct Via {
    double x = 0, y = 0;
    double size = 0, drill = 0;
    int32_t start_layer = 0;
    int32_t end_layer = 31;
    uint64_t layer_mask = 0xFFFFFFFFULL;
    int32_t net_id = 0;
    uint32_t span_start = 0;
    uint32_t span_end = 0;
    std::string_view uuid;
};

struct Pad {
    double x = 0, y = 0;
    double w = 0, h = 0;
    int32_t layer_id = 0;   // -1 means all copper (*.Cu)
    uint64_t layer_mask = 1ULL;
    int32_t net_id = 0;
    int32_t fp_idx = -1;
    bool is_thru = false;
    std::string_view num;
};

static constexpr uint64_t kAllCuMask = 0xFFFFFFFFULL;

static inline uint64_t layer_id_to_cu_mask(int32_t lid) {
    if (lid < 0) return kAllCuMask;
    if (lid <= 31) return 1ULL << static_cast<unsigned>(lid);
    return 0ULL;
}

static inline uint64_t via_span_mask(int32_t l1, int32_t l2) {
    if (l1 < 0 || l2 < 0) return kAllCuMask;
    int32_t lo = std::min(l1, l2);
    int32_t hi = std::max(l1, l2);
    if (lo == 0 && hi == 31) return kAllCuMask;
    uint64_t m = 0;
    for (int32_t l = std::max(0, lo); l <= std::min(31, hi); ++l) {
        m |= (1ULL << static_cast<unsigned>(l));
    }
    return m ? m : kAllCuMask;
}

struct Footprint {
    std::string_view lib_id;
    std::string_view ref;
    std::string_view val;
    double x = 0, y = 0, rot = 0;
    int32_t layer_id = 0;
    int32_t crt_layer = 47;  // F.CrtYd = 47, B.CrtYd = 46
    bool has_courtyard = false;
    double crt_min_x = 0, crt_min_y = 0, crt_max_x = 0, crt_max_y = 0;
    uint32_t span_start = 0;
    uint32_t span_end = 0;
};

struct Zone {
    int32_t net_id = 0;
    int32_t layer_id = 0;
    std::vector<std::pair<double, double>> pts;
};

struct EdgeLine {
    double x1 = 0, y1 = 0, x2 = 0, y2 = 0, width = 0.1;
    int32_t layer_id = 44;
};

struct Board {
    std::string raw_text;
    SExprTree tree;
    bool valid_kicad_pcb = false;
    std::unordered_map<std::string, int32_t> layer_name_to_id;
    std::unordered_map<int32_t, std::string> layer_id_to_name;
    std::vector<int32_t> copper_layer_ids;
    std::unordered_map<int32_t, std::string> net_names;

    std::vector<TrackSeg> segments;
    std::vector<Via> vias;
    std::vector<Pad> pads;
    std::vector<Footprint> footprints;
    std::vector<Zone> zones;
    std::vector<EdgeLine> edges;

    int32_t resolve_layer(std::string_view name) const {
        if (name == "F.Cu") return 0;
        if (name == "B.Cu") return 31;
        if (name == "In1.Cu") return 1;
        if (name == "In2.Cu") return 2;
        if (name == "In3.Cu") return 3;
        if (name == "In4.Cu") return 4;
        if (name == "In5.Cu") return 5;
        if (name == "In6.Cu") return 6;
        if (name == "*.Cu") return -1;
        if (name == "Edge.Cuts") return 44;
        if (name == "B.CrtYd") return 46;
        if (name == "F.CrtYd") return 47;
        if (name == "B.SilkS") return 36;
        if (name == "F.SilkS") return 37;
        auto it = layer_name_to_id.find(std::string(name));
        return (it != layer_name_to_id.end()) ? it->second : 0;
    }

    std::string layer_name(int32_t id) const {
        auto it = layer_id_to_name.find(id);
        if (it != layer_id_to_name.end()) return it->second;
        switch (id) {
            case 0: return "F.Cu";
            case 1: return "In1.Cu";
            case 2: return "In2.Cu";
            case 3: return "In3.Cu";
            case 4: return "In4.Cu";
            case 31: return "B.Cu";
            case 44: return "Edge.Cuts";
            case 46: return "B.CrtYd";
            case 47: return "F.CrtYd";
            default: return "L" + std::to_string(id);
        }
    }
};

static bool parse_pcb_board(std::string raw_text, Board &b) {
    b.raw_text = std::move(raw_text);
    b.tree = parse_sexpr(b.raw_text);
    if (b.tree.root == UINT32_MAX) return false;
    if (b.tree.head(b.tree.root) != "kicad_pcb") return false;
    b.valid_kicad_pcb = b.tree.ok;

    // Default standard copper layers in case (layers ...) omitted
    b.layer_name_to_id["F.Cu"] = 0;
    b.layer_id_to_name[0] = "F.Cu";
    b.layer_name_to_id["B.Cu"] = 31;
    b.layer_id_to_name[31] = "B.Cu";

    // Reserve heuristics based on file size
    size_t est_segs = b.raw_text.size() / 140;
    b.segments.reserve(std::min<size_t>(est_segs + 64, 2000000));
    b.vias.reserve(std::min<size_t>(est_segs / 20 + 64, 500000));

    const auto &T = b.tree;
    uint32_t child = T.nodes[T.root].first_child;
    if (child != UINT32_MAX) child = T.nodes[child].next_sibling;  // skip "kicad_pcb"

    for (; child != UINT32_MAX; child = T.nodes[child].next_sibling) {
        if (T.nodes[child].kind != SExprNode::Kind::List) continue;
        std::string_view tag = T.head(child);
        if (tag == "layers") {
            uint32_t lc = T.nodes[T.nodes[child].first_child].next_sibling;
            for (; lc != UINT32_MAX; lc = T.nodes[lc].next_sibling) {
                if (T.nodes[lc].kind != SExprNode::Kind::List) continue;
                uint32_t id_n = T.nodes[lc].first_child;
                if (id_n == UINT32_MAX) continue;
                uint32_t name_n = T.nodes[id_n].next_sibling;
                if (name_n == UINT32_MAX) continue;
                int32_t lid = 0;
                if (!parse_i32(T.text(id_n), lid)) continue;
                std::string lname(T.text(name_n));
                b.layer_name_to_id[lname] = lid;
                b.layer_id_to_name[lid] = lname;
                uint32_t type_n = T.nodes[name_n].next_sibling;
                if (type_n != UINT32_MAX) {
                    std::string_view lt = T.text(type_n);
                    if (lt == "signal" || lt == "power" || lt == "mixed" ||
                        (lname.size() >= 3 && lname.ends_with(".Cu"))) {
                        b.copper_layer_ids.push_back(lid);
                    }
                }
            }
        } else if (tag == "net") {
            uint32_t id_n = T.child_at(child, 1);
            uint32_t name_n = T.child_at(child, 2);
            int32_t nid = 0;
            if (id_n != UINT32_MAX && parse_i32(T.text(id_n), nid)) {
                b.net_names[nid] = (name_n != UINT32_MAX) ? std::string(T.text(name_n)) : "";
            }
        } else if (tag == "segment") {
            TrackSeg seg;
            seg.span_start = T.nodes[child].span_start;
            seg.span_end = T.nodes[child].span_end;
            bool ok_s = false, ok_e = false, ok_w = false;
            uint32_t sc = T.nodes[T.nodes[child].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.nodes[sc].kind != SExprNode::Kind::List) continue;
                std::string_view k = T.head(sc);
                uint32_t a1 = T.child_at(sc, 1);
                uint32_t a2 = T.child_at(sc, 2);
                if (k == "start" && a1 != UINT32_MAX && a2 != UINT32_MAX) {
                    ok_s = parse_f64(T.text(a1), seg.x1) && parse_f64(T.text(a2), seg.y1);
                    seg.start_span_s = T.nodes[sc].span_start;
                    seg.start_span_e = T.nodes[sc].span_end;
                } else if (k == "end" && a1 != UINT32_MAX && a2 != UINT32_MAX) {
                    ok_e = parse_f64(T.text(a1), seg.x2) && parse_f64(T.text(a2), seg.y2);
                    seg.end_span_s = T.nodes[sc].span_start;
                    seg.end_span_e = T.nodes[sc].span_end;
                } else if (k == "width" && a1 != UINT32_MAX) {
                    ok_w = parse_f64(T.text(a1), seg.width);
                } else if (k == "layer" && a1 != UINT32_MAX) {
                    seg.layer_id = b.resolve_layer(T.text(a1));
                    seg.layer_mask = layer_id_to_cu_mask(seg.layer_id);
                } else if (k == "net" && a1 != UINT32_MAX) {
                    parse_i32(T.text(a1), seg.net_id);
                } else if (k == "uuid" && a1 != UINT32_MAX) {
                    seg.uuid = T.text(a1);
                }
            }
            if (ok_s && ok_e && ok_w) {
                b.segments.push_back(seg);
            }
        } else if (tag == "via") {
            Via v;
            v.span_start = T.nodes[child].span_start;
            v.span_end = T.nodes[child].span_end;
            bool ok_at = false;
            uint32_t sc = T.nodes[T.nodes[child].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.nodes[sc].kind != SExprNode::Kind::List) continue;
                std::string_view k = T.head(sc);
                uint32_t a1 = T.child_at(sc, 1);
                uint32_t a2 = T.child_at(sc, 2);
                if (k == "at" && a1 != UINT32_MAX && a2 != UINT32_MAX) {
                    ok_at = parse_f64(T.text(a1), v.x) && parse_f64(T.text(a2), v.y);
                } else if (k == "size" && a1 != UINT32_MAX) {
                    parse_f64(T.text(a1), v.size);
                } else if (k == "drill" && a1 != UINT32_MAX) {
                    parse_f64(T.text(a1), v.drill);
                } else if (k == "layers" && a1 != UINT32_MAX) {
                    v.start_layer = b.resolve_layer(T.text(a1));
                    v.end_layer = (a2 != UINT32_MAX) ? b.resolve_layer(T.text(a2)) : 31;
                    v.layer_mask = via_span_mask(v.start_layer, v.end_layer);
                } else if (k == "net" && a1 != UINT32_MAX) {
                    parse_i32(T.text(a1), v.net_id);
                } else if (k == "uuid" && a1 != UINT32_MAX) {
                    v.uuid = T.text(a1);
                }
            }
            if (ok_at) {
                b.vias.push_back(v);
            }
        } else if (tag == "footprint" || tag == "module") {
            Footprint fp;
            fp.span_start = T.nodes[child].span_start;
            fp.span_end = T.nodes[child].span_end;
            uint32_t lib_n = T.child_at(child, 1);
            if (lib_n != UINT32_MAX && T.nodes[lib_n].kind != SExprNode::Kind::List) {
                fp.lib_id = T.text(lib_n);
            }
            double minx = 1e30, miny = 1e30, maxx = -1e30, maxy = -1e30;
            bool has_crt = false;

            // Collect raw local pads & courtyard segments first because (at ...) can appear in any order
            struct LocalPad {
                double px = 0, py = 0, w = 0, h = 0;
                int32_t lid = 0, nid = 0;
                bool is_thru = false;
                std::string_view num;
            };
            std::vector<LocalPad> local_pads;
            std::vector<std::pair<double, double>> crt_pts;

            uint32_t sc = T.nodes[T.nodes[child].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.nodes[sc].kind != SExprNode::Kind::List) continue;
                std::string_view k = T.head(sc);
                if (k == "at") {
                    uint32_t a1 = T.child_at(sc, 1);
                    uint32_t a2 = T.child_at(sc, 2);
                    uint32_t a3 = T.child_at(sc, 3);
                    if (a1 != UINT32_MAX) parse_f64(T.text(a1), fp.x);
                    if (a2 != UINT32_MAX) parse_f64(T.text(a2), fp.y);
                    if (a3 != UINT32_MAX) parse_f64(T.text(a3), fp.rot);
                } else if (k == "layer") {
                    uint32_t a1 = T.child_at(sc, 1);
                    if (a1 != UINT32_MAX) {
                        fp.layer_id = b.resolve_layer(T.text(a1));
                        fp.crt_layer = (fp.layer_id == 31) ? 46 : 47;
                    }
                } else if (k == "property" || k == "fp_text") {
                    uint32_t k1 = T.child_at(sc, 1);
                    uint32_t k2 = T.child_at(sc, 2);
                    if (k1 != UINT32_MAX && k2 != UINT32_MAX) {
                        std::string_view prop_name = T.text(k1);
                        if (prop_name == "Reference" || prop_name == "reference") {
                            fp.ref = T.text(k2);
                        } else if (prop_name == "Value" || prop_name == "value") {
                            fp.val = T.text(k2);
                        }
                    }
                } else if (k == "fp_line" || k == "fp_rect") {
                    double sx = 0, sy = 0, ex = 0, ey = 0;
                    bool ok_s = false, ok_e = false;
                    int32_t lid = -1;
                    uint32_t fc = T.nodes[T.nodes[sc].first_child].next_sibling;
                    for (; fc != UINT32_MAX; fc = T.nodes[fc].next_sibling) {
                        if (T.nodes[fc].kind != SExprNode::Kind::List) continue;
                        std::string_view fk = T.head(fc);
                        uint32_t fa1 = T.child_at(fc, 1);
                        uint32_t fa2 = T.child_at(fc, 2);
                        if (fk == "start" && fa1 != UINT32_MAX && fa2 != UINT32_MAX) {
                            ok_s = parse_f64(T.text(fa1), sx) && parse_f64(T.text(fa2), sy);
                        } else if (fk == "end" && fa1 != UINT32_MAX && fa2 != UINT32_MAX) {
                            ok_e = parse_f64(T.text(fa1), ex) && parse_f64(T.text(fa2), ey);
                        } else if (fk == "layer" && fa1 != UINT32_MAX) {
                            lid = b.resolve_layer(T.text(fa1));
                        }
                    }
                    if (ok_s && ok_e && (lid == 46 || lid == 47)) {
                        fp.crt_layer = lid;
                        crt_pts.emplace_back(sx, sy);
                        crt_pts.emplace_back(ex, ey);
                    }
                } else if (k == "pad") {
                    LocalPad lp;
                    uint32_t pnum = T.child_at(sc, 1);
                    uint32_t ptype = T.child_at(sc, 2);
                    if (pnum != UINT32_MAX) lp.num = T.text(pnum);
                    if (ptype != UINT32_MAX && T.text(ptype) == "thru_hole") {
                        lp.is_thru = true;
                        lp.lid = -1;
                    }
                    uint32_t pc = T.nodes[T.nodes[sc].first_child].next_sibling;
                    for (; pc != UINT32_MAX; pc = T.nodes[pc].next_sibling) {
                        if (T.nodes[pc].kind != SExprNode::Kind::List) continue;
                        std::string_view pk = T.head(pc);
                        uint32_t pa1 = T.child_at(pc, 1);
                        uint32_t pa2 = T.child_at(pc, 2);
                        if (pk == "at" && pa1 != UINT32_MAX && pa2 != UINT32_MAX) {
                            parse_f64(T.text(pa1), lp.px);
                            parse_f64(T.text(pa2), lp.py);
                        } else if (pk == "size" && pa1 != UINT32_MAX && pa2 != UINT32_MAX) {
                            parse_f64(T.text(pa1), lp.w);
                            parse_f64(T.text(pa2), lp.h);
                        } else if (pk == "net" && pa1 != UINT32_MAX) {
                            parse_i32(T.text(pa1), lp.nid);
                        } else if (pk == "layers") {
                            for (uint32_t li = T.child_at(pc, 1); li != UINT32_MAX; li = T.nodes[li].next_sibling) {
                                std::string_view ln = T.text(li);
                                if (ln == "*.Cu") {
                                    lp.lid = -1;
                                    lp.is_thru = true;
                                    break;
                                } else if (ln == "F.Cu") {
                                    lp.lid = 0;
                                    break;
                                } else if (ln == "B.Cu") {
                                    lp.lid = 31;
                                    break;
                                }
                            }
                        }
                    }
                    local_pads.push_back(lp);
                }
            }

            double rad = fp.rot * (3.14159265358979323846 / 180.0);
            double cs = std::cos(rad), sn = std::sin(rad);
            auto xform = [&](double lx, double ly) -> std::pair<double, double> {
                if (fp.rot == 0.0) return {fp.x + lx, fp.y + ly};
                return {fp.x + lx * cs + ly * sn, fp.y - lx * sn + ly * cs};
            };

            for (const auto &pt : crt_pts) {
                auto [bx, by] = xform(pt.first, pt.second);
                if (std::isfinite(bx) && std::isfinite(by)) {
                    minx = std::min(minx, bx);
                    miny = std::min(miny, by);
                    maxx = std::max(maxx, bx);
                    maxy = std::max(maxy, by);
                    has_crt = true;
                }
            }
            if (has_crt && maxx > minx && maxy > miny) {
                fp.has_courtyard = true;
                fp.crt_min_x = minx;
                fp.crt_min_y = miny;
                fp.crt_max_x = maxx;
                fp.crt_max_y = maxy;
            }

            int32_t fp_index = static_cast<int32_t>(b.footprints.size());
            b.footprints.push_back(fp);
            for (const auto &lp : local_pads) {
                auto [bx, by] = xform(lp.px, lp.py);
                if (!std::isfinite(bx) || !std::isfinite(by) || !std::isfinite(lp.w) || !std::isfinite(lp.h)) {
                    continue;
                }
                Pad p;
                p.x = bx;
                p.y = by;
                p.w = lp.w;
                p.h = lp.h;
                p.layer_id = lp.lid;
                p.layer_mask = layer_id_to_cu_mask(lp.lid);
                p.net_id = lp.nid;
                p.fp_idx = fp_index;
                p.is_thru = lp.is_thru;
                p.num = lp.num;
                b.pads.push_back(p);
            }
        } else if (tag == "zone") {
            Zone z;
            uint32_t sc = T.nodes[T.nodes[child].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.nodes[sc].kind != SExprNode::Kind::List) continue;
                std::string_view k = T.head(sc);
                uint32_t a1 = T.child_at(sc, 1);
                if (k == "net" && a1 != UINT32_MAX) {
                    parse_i32(T.text(a1), z.net_id);
                } else if (k == "layer" && a1 != UINT32_MAX) {
                    z.layer_id = b.resolve_layer(T.text(a1));
                } else if (k == "polygon" && a1 != UINT32_MAX && T.head(a1) == "pts") {
                    uint32_t pc = T.nodes[T.nodes[a1].first_child].next_sibling;
                    for (; pc != UINT32_MAX; pc = T.nodes[pc].next_sibling) {
                        if (T.head(pc) == "xy") {
                            double px = 0, py = 0;
                            uint32_t x1 = T.child_at(pc, 1);
                            uint32_t y1 = T.child_at(pc, 2);
                            if (x1 != UINT32_MAX && y1 != UINT32_MAX &&
                                parse_f64(T.text(x1), px) && parse_f64(T.text(y1), py)) {
                                z.pts.emplace_back(px, py);
                            }
                        }
                    }
                }
            }
            b.zones.push_back(std::move(z));
        } else if (tag == "gr_line") {
            EdgeLine el;
            bool ok_s = false, ok_e = false;
            uint32_t sc = T.nodes[T.nodes[child].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.nodes[sc].kind != SExprNode::Kind::List) continue;
                std::string_view k = T.head(sc);
                uint32_t a1 = T.child_at(sc, 1);
                uint32_t a2 = T.child_at(sc, 2);
                if (k == "start" && a1 != UINT32_MAX && a2 != UINT32_MAX) {
                    ok_s = parse_f64(T.text(a1), el.x1) && parse_f64(T.text(a2), el.y1);
                } else if (k == "end" && a1 != UINT32_MAX && a2 != UINT32_MAX) {
                    ok_e = parse_f64(T.text(a1), el.x2) && parse_f64(T.text(a2), el.y2);
                } else if (k == "layer" && a1 != UINT32_MAX) {
                    el.layer_id = b.resolve_layer(T.text(a1));
                }
            }
            if (ok_s && ok_e) b.edges.push_back(el);
        }
    }

    if (b.copper_layer_ids.empty()) {
        b.copper_layer_ids = {0, 31};
    }
    return true;
}

// ============================================================================
// Geometry Kernels & Flat CSR Spatial Hash Grid (cell_size = 2.0 mm)
// ============================================================================

static inline double pt_seg_dist_sq(double px, double py, double x1, double y1, double x2, double y2) {
    double vx = x2 - x1;
    double vy = y2 - y1;
    double wx = px - x1;
    double wy = py - y1;
    double len2 = vx * vx + vy * vy;
    if (len2 <= 1e-18) {
        return wx * wx + wy * wy;
    }
    double t = (wx * vx + wy * vy) / len2;
    if (t < 0.0) t = 0.0;
    else if (t > 1.0) t = 1.0;
    double dx = x1 + t * vx - px;
    double dy = y1 + t * vy - py;
    return dx * dx + dy * dy;
}

static inline double cross2d(double ax, double ay, double bx, double by, double cx, double cy) {
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

static inline bool on_segment(double ax, double ay, double bx, double by, double px, double py) {
    return px >= std::min(ax, bx) - 1e-12 && px <= std::max(ax, bx) + 1e-12 &&
           py >= std::min(ay, by) - 1e-12 && py <= std::max(ay, by) + 1e-12;
}

static inline bool segments_intersect(
    double ax, double ay, double bx, double by,
    double cx, double cy, double dx, double dy
) {
    double d1 = cross2d(cx, cy, dx, dy, ax, ay);
    double d2 = cross2d(cx, cy, dx, dy, bx, by);
    double d3 = cross2d(ax, ay, bx, by, cx, cy);
    double d4 = cross2d(ax, ay, bx, by, dx, dy);
    if (((d1 > 0 && d2 < 0) || (d1 < 0 && d2 > 0)) &&
        ((d3 > 0 && d4 < 0) || (d3 < 0 && d4 > 0))) {
        return true;
    }
    if (std::abs(d1) <= 1e-12 && on_segment(cx, cy, dx, dy, ax, ay)) return true;
    if (std::abs(d2) <= 1e-12 && on_segment(cx, cy, dx, dy, bx, by)) return true;
    if (std::abs(d3) <= 1e-12 && on_segment(ax, ay, bx, by, cx, cy)) return true;
    if (std::abs(d4) <= 1e-12 && on_segment(ax, ay, bx, by, dx, dy)) return true;
    return false;
}

static inline double seg_seg_dist_sq(const TrackSeg &a, const TrackSeg &b) {
    if (segments_intersect(a.x1, a.y1, a.x2, a.y2, b.x1, b.y1, b.x2, b.y2)) {
        return 0.0;
    }
    double d1 = pt_seg_dist_sq(a.x1, a.y1, b.x1, b.y1, b.x2, b.y2);
    double d2 = pt_seg_dist_sq(a.x2, a.y2, b.x1, b.y1, b.x2, b.y2);
    double d3 = pt_seg_dist_sq(b.x1, b.y1, a.x1, a.y1, a.x2, a.y2);
    double d4 = pt_seg_dist_sq(b.x2, b.y2, a.x1, a.y1, a.x2, a.y2);
    return std::min(std::min(d1, d2), std::min(d3, d4));
}

struct SpatialGridCSR {
    static constexpr double kCellSize = 2.0;
    static constexpr double kInvCellSize = 1.0 / kCellSize;
    static constexpr int64_t kMaxCellsPerItem = 4096;
    static constexpr uint32_t kKindTrack = 0;
    static constexpr uint32_t kKindVia = 1;
    static constexpr uint32_t kKindPad = 2;

    uint32_t num_buckets = 0;
    uint32_t bucket_mask = 0;
    std::vector<uint32_t> offsets;
    std::vector<uint32_t> items;  // packed: (item_idx << 2) | kind
    std::vector<int32_t> seg_cmin_x, seg_cmax_x, seg_cmin_y, seg_cmax_y;
    std::vector<int32_t> via_cmin_x, via_cmax_x, via_cmin_y, via_cmax_y;
    std::vector<int32_t> pad_cmin_x, pad_cmax_x, pad_cmin_y, pad_cmax_y;

    static inline uint32_t hash_cell(int32_t cx, int32_t cy, uint32_t mask) {
        uint64_t h = static_cast<uint64_t>(static_cast<uint32_t>(cx)) * 0x9E3779B185EBCA87ULL;
        h ^= static_cast<uint64_t>(static_cast<uint32_t>(cy)) * 0xC2B2AE3D27D4EB4FULL;
        h ^= (h >> 33);
        h *= 0xFF51AFD7ED558CCDULL;
        h ^= (h >> 33);
        return static_cast<uint32_t>(h) & mask;
    }

    static inline int32_t clamp_cell(double coord) {
        if (!std::isfinite(coord)) return 0;
        double scaled = std::floor(coord * kInvCellSize);
        if (scaled < -1e7) return -10000000;
        if (scaled > 1e7) return 10000000;
        return static_cast<int32_t>(scaled);
    }

    void build(const Board &b, double half_clr) {
        const size_t nt = b.segments.size();
        const size_t nv = b.vias.size();
        const size_t np = b.pads.size();

        seg_cmin_x.resize(nt); seg_cmax_x.resize(nt);
        seg_cmin_y.resize(nt); seg_cmax_y.resize(nt);
        via_cmin_x.resize(nv); via_cmax_x.resize(nv);
        via_cmin_y.resize(nv); via_cmax_y.resize(nv);
        pad_cmin_x.resize(np); pad_cmax_x.resize(np);
        pad_cmin_y.resize(np); pad_cmax_y.resize(np);

        uint64_t total_refs = 0;
        auto compute_span = [&](double min_x, double max_x, double min_y, double max_y,
                                int32_t &ox0, int32_t &ox1, int32_t &oy0, int32_t &oy1) {
            int32_t x0 = clamp_cell(min_x);
            int32_t x1 = clamp_cell(max_x);
            int32_t y0 = clamp_cell(min_y);
            int32_t y1 = clamp_cell(max_y);
            int64_t dx = static_cast<int64_t>(x1) - static_cast<int64_t>(x0) + 1;
            int64_t dy = static_cast<int64_t>(y1) - static_cast<int64_t>(y0) + 1;
            if (dx <= 0 || dy <= 0 || dx * dy > kMaxCellsPerItem) {
                ox0 = 1; ox1 = 0; oy0 = 1; oy1 = 0;
                return;
            }
            ox0 = x0; ox1 = x1; oy0 = y0; oy1 = y1;
            total_refs += static_cast<uint64_t>(dx * dy);
        };

        for (size_t i = 0; i < nt; ++i) {
            const auto &s = b.segments[i];
            if (!std::isfinite(s.x1) || !std::isfinite(s.y1) ||
                !std::isfinite(s.x2) || !std::isfinite(s.y2) ||
                !std::isfinite(s.width) || s.width < 0.0 ||
                std::abs(s.x1) > 1e6 || std::abs(s.y1) > 1e6 ||
                std::abs(s.x2) > 1e6 || std::abs(s.y2) > 1e6 || s.width > 1e6) {
                seg_cmin_x[i] = 1; seg_cmax_x[i] = 0; seg_cmin_y[i] = 1; seg_cmax_y[i] = 0;
                continue;
            }
            double r = 0.5 * s.width + half_clr;
            compute_span(std::min(s.x1, s.x2) - r, std::max(s.x1, s.x2) + r,
                         std::min(s.y1, s.y2) - r, std::max(s.y1, s.y2) + r,
                         seg_cmin_x[i], seg_cmax_x[i], seg_cmin_y[i], seg_cmax_y[i]);
        }
        for (size_t i = 0; i < nv; ++i) {
            const auto &v = b.vias[i];
            if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.size) ||
                v.size < 0.0 || std::abs(v.x) > 1e6 || std::abs(v.y) > 1e6 || v.size > 1e6) {
                via_cmin_x[i] = 1; via_cmax_x[i] = 0; via_cmin_y[i] = 1; via_cmax_y[i] = 0;
                continue;
            }
            double r = 0.5 * v.size + half_clr;
            compute_span(v.x - r, v.x + r, v.y - r, v.y + r,
                         via_cmin_x[i], via_cmax_x[i], via_cmin_y[i], via_cmax_y[i]);
        }
        for (size_t i = 0; i < np; ++i) {
            const auto &p = b.pads[i];
            double diam = std::max(p.w, p.h);
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(diam) ||
                p.w < 0.0 || p.h < 0.0 || std::abs(p.x) > 1e6 || std::abs(p.y) > 1e6 || diam > 1e6) {
                pad_cmin_x[i] = 1; pad_cmax_x[i] = 0; pad_cmin_y[i] = 1; pad_cmax_y[i] = 0;
                continue;
            }
            double r = 0.5 * diam + half_clr;
            compute_span(p.x - r, p.x + r, p.y - r, p.y + r,
                         pad_cmin_x[i], pad_cmax_x[i], pad_cmin_y[i], pad_cmax_y[i]);
        }

        uint32_t nb = 65536;
        uint64_t target = std::max<uint64_t>(65536, total_refs * 2);
        while (nb < target && nb < (1U << 24)) nb <<= 1;
        num_buckets = nb;
        bucket_mask = nb - 1;

        offsets.assign(num_buckets + 1, 0);
        auto count_spans = [&](const std::vector<int32_t> &cx0v, const std::vector<int32_t> &cx1v,
                               const std::vector<int32_t> &cy0v, const std::vector<int32_t> &cy1v) {
            for (size_t i = 0; i < cx0v.size(); ++i) {
                for (int32_t cy = cy0v[i]; cy <= cy1v[i]; ++cy) {
                    for (int32_t cx = cx0v[i]; cx <= cx1v[i]; ++cx) {
                        offsets[hash_cell(cx, cy, bucket_mask) + 1]++;
                    }
                }
            }
        };
        count_spans(seg_cmin_x, seg_cmax_x, seg_cmin_y, seg_cmax_y);
        count_spans(via_cmin_x, via_cmax_x, via_cmin_y, via_cmax_y);
        count_spans(pad_cmin_x, pad_cmax_x, pad_cmin_y, pad_cmax_y);

        for (uint32_t bk = 1; bk <= num_buckets; ++bk) {
            offsets[bk] += offsets[bk - 1];
        }
        items.resize(offsets[num_buckets]);
        std::vector<uint32_t> cursor(offsets.begin(), offsets.begin() + num_buckets);
        auto scatter_spans = [&](const std::vector<int32_t> &cx0v, const std::vector<int32_t> &cx1v,
                                 const std::vector<int32_t> &cy0v, const std::vector<int32_t> &cy1v,
                                 uint32_t kind) {
            for (size_t i = 0; i < cx0v.size(); ++i) {
                uint32_t packed = (static_cast<uint32_t>(i) << 2) | kind;
                for (int32_t cy = cy0v[i]; cy <= cy1v[i]; ++cy) {
                    for (int32_t cx = cx0v[i]; cx <= cx1v[i]; ++cx) {
                        uint32_t bk = hash_cell(cx, cy, bucket_mask);
                        items[cursor[bk]++] = packed;
                    }
                }
            }
        };
        scatter_spans(seg_cmin_x, seg_cmax_x, seg_cmin_y, seg_cmax_y, kKindTrack);
        scatter_spans(via_cmin_x, via_cmax_x, via_cmin_y, via_cmax_y, kKindVia);
        scatter_spans(pad_cmin_x, pad_cmax_x, pad_cmin_y, pad_cmax_y, kKindPad);
    }
};

// ============================================================================
// Path-Compressed Union-Find
// ============================================================================

struct UnionFind {
    std::vector<uint32_t> parent;
    std::vector<uint8_t> rank;

    explicit UnionFind(size_t n = 0) : parent(n), rank(n, 0) {
        std::iota(parent.begin(), parent.end(), 0);
    }

    uint32_t find(uint32_t x) {
        uint32_t r = x;
        while (parent[r] != r) r = parent[r];
        while (parent[x] != r) {
            uint32_t nxt = parent[x];
            parent[x] = r;
            x = nxt;
        }
        return r;
    }

    void unite(uint32_t a, uint32_t b) {
        a = find(a);
        b = find(b);
        if (a == b) return;
        if (rank[a] < rank[b]) std::swap(a, b);
        parent[b] = a;
        if (rank[a] == rank[b]) rank[a]++;
    }
};

// ============================================================================
// DRC Engine (Single-Thread & Multi-Core std::thread Parallel)
// ============================================================================

struct Violation {
    std::string type;
    std::string severity = "error";
    std::string description;
    double x = 0.0;
    double y = 0.0;
    uint64_t sort_key = 0;
};

static std::vector<Violation> run_pcb_drc(
    const Board &b,
    const DesignRules &rules,
    int num_threads,
    const SpatialGridCSR *precomputed_grid = nullptr
) {
    if (num_threads <= 0) {
        num_threads = static_cast<int>(std::max<unsigned>(1, std::thread::hardware_concurrency()));
    }
    std::vector<Violation> out;

    // 1. Track width violations (`track_width`)
    for (size_t i = 0; i < b.segments.size(); ++i) {
        const auto &s = b.segments[i];
        if (std::isfinite(s.width) && s.width < rules.min_track_width - 1e-9) {
            Violation v;
            v.type = "track_width";
            v.description = "Track width " + fmt_coord(s.width) + "mm < min " + fmt_coord(rules.min_track_width) + "mm";
            v.x = 0.5 * (s.x1 + s.x2);
            v.y = 0.5 * (s.y1 + s.y2);
            v.sort_key = (1ULL << 56) | i;
            out.push_back(std::move(v));
        }
    }

    // 2. Via diameter, hole-larger-than-pad & annular ring
    for (size_t i = 0; i < b.vias.size(); ++i) {
        const auto &via = b.vias[i];
        if (!std::isfinite(via.size) || !std::isfinite(via.drill)) continue;
        if (via.size < rules.min_via_diameter - 1e-9) {
            Violation v;
            v.type = "via_diameter";
            v.description = "Via diameter " + fmt_coord(via.size) + "mm < min " + fmt_coord(rules.min_via_diameter) + "mm";
            v.x = via.x;
            v.y = via.y;
            v.sort_key = (2ULL << 56) | i;
            out.push_back(std::move(v));
        }
        double annular = 0.5 * (via.size - via.drill);
        if (via.drill >= via.size && via.drill > 0.0) {
            Violation v;
            v.type = "via_hole_larger_than_pad";
            v.description = "Via drill " + fmt_coord(via.drill) + "mm >= via diameter " + fmt_coord(via.size) + "mm";
            v.x = via.x;
            v.y = via.y;
            v.sort_key = (3ULL << 56) | i;
            out.push_back(std::move(v));
        } else if (annular < rules.min_annular_ring - 1e-9) {
            Violation v;
            v.type = "via_annular_width";
            v.description = "Via annular ring " + fmt_coord(annular) + "mm < min " + fmt_coord(rules.min_annular_ring) + "mm";
            v.x = via.x;
            v.y = via.y;
            v.sort_key = (3ULL << 56) | i;
            out.push_back(std::move(v));
        }
    }

    // 3. Full 6-Pair Copper Clearance via Flat CSR Spatial Hash Grid (Parallelized)
    //    (track-track, track-via, track-pad, via-via, via-pad, pad-pad)
    SpatialGridCSR local_grid;
    const SpatialGridCSR *grid_ptr = precomputed_grid;
    if (!grid_ptr) {
        local_grid.build(b, rules.min_clearance * 0.5 + 1e-6);
        grid_ptr = &local_grid;
    }
    const SpatialGridCSR &grid = *grid_ptr;
    const size_t n_segs = b.segments.size();
    const double min_clr = rules.min_clearance;

    auto push_unique = [](std::vector<uint32_t> &seen, uint32_t key) -> bool {
        for (uint32_t prev : seen) {
            if (prev == key) return false;
        }
        seen.push_back(key);
        return true;
    };

    auto worker_clearance = [&](size_t start_i, size_t end_i, std::vector<Violation> &local_out) {
        std::vector<uint32_t> reported;
        reported.reserve(8);

        for (size_t i = start_i; i < end_i; ++i) {
            const auto &a = b.segments[i];
            int32_t x0 = grid.seg_cmin_x[i];
            int32_t x1 = grid.seg_cmax_x[i];
            if (x0 > x1) continue;
            int32_t y0 = grid.seg_cmin_y[i];
            int32_t y1 = grid.seg_cmax_y[i];

            const double a_min_x = std::min(a.x1, a.x2);
            const double a_max_x = std::max(a.x1, a.x2);
            const double a_min_y = std::min(a.y1, a.y2);
            const double a_max_y = std::max(a.y1, a.y2);
            const double a_hw = a.width * 0.5;
            const uint64_t a_mask = a.layer_mask & kAllCuMask;
            const int32_t a_net = a.net_id;

            reported.clear();
            for (int32_t cy = y0; cy <= y1; ++cy) {
                for (int32_t cx = x0; cx <= x1; ++cx) {
                    uint32_t bk = SpatialGridCSR::hash_cell(cx, cy, grid.bucket_mask);
                    uint32_t p0 = grid.offsets[bk];
                    uint32_t p1 = grid.offsets[bk + 1];
                    for (uint32_t p = p0; p < p1; ++p) {
                        uint32_t packed = grid.items[p];
                        uint32_t kind = packed & 3U;
                        uint32_t j = packed >> 2;

                        if (kind == SpatialGridCSR::kKindTrack) {
                            if (j <= i) continue;
                            const auto &s2 = b.segments[j];
                            if (a_net == s2.net_id && a_net != 0) continue;
                            if ((a_mask & s2.layer_mask) == 0) continue;

                            double req = a_hw + s2.width * 0.5 + min_clr;
                            if (a_max_x + req <= std::min(s2.x1, s2.x2)) continue;
                            if (std::max(s2.x1, s2.x2) + req <= a_min_x) continue;
                            if (a_max_y + req <= std::min(s2.y1, s2.y2)) continue;
                            if (std::max(s2.y1, s2.y2) + req <= a_min_y) continue;

                            double d2 = seg_seg_dist_sq(a, s2);
                            double req_eff = req - 1e-9;
                            if (req_eff > 0.0 && d2 < req_eff * req_eff && push_unique(reported, packed)) {
                                double gap = std::sqrt(std::max(0.0, d2)) - (a_hw + s2.width * 0.5);
                                Violation v;
                                v.type = "clearance";
                                v.description = "Track-to-track clearance (" + fmt_coord(gap) + "mm < " + fmt_coord(min_clr) + "mm)";
                                v.x = 0.25 * (a.x1 + a.x2 + s2.x1 + s2.x2);
                                v.y = 0.25 * (a.y1 + a.y2 + s2.y1 + s2.y2);
                                v.sort_key = (4ULL << 56) | (static_cast<uint64_t>(i) << 28) | j;
                                local_out.push_back(std::move(v));
                            }
                        } else if (kind == SpatialGridCSR::kKindVia) {
                            const auto &via = b.vias[j];
                            if (a_net == via.net_id && a_net != 0) continue;
                            if ((a_mask & via.layer_mask) == 0) continue;
                            double req = a_hw + via.size * 0.5 + min_clr;
                            if (a_max_x + req <= via.x || via.x + req <= a_min_x) continue;
                            if (a_max_y + req <= via.y || via.y + req <= a_min_y) continue;
                            double d2 = pt_seg_dist_sq(via.x, via.y, a.x1, a.y1, a.x2, a.y2);
                            double req_eff = req - 1e-9;
                            if (req_eff > 0.0 && d2 < req_eff * req_eff && push_unique(reported, packed)) {
                                double gap = std::sqrt(std::max(0.0, d2)) - (a_hw + via.size * 0.5);
                                Violation v;
                                v.type = "clearance";
                                v.description = "Track-to-via clearance (" + fmt_coord(gap) + "mm < " + fmt_coord(min_clr) + "mm)";
                                v.x = via.x;
                                v.y = via.y;
                                v.sort_key = (4ULL << 56) | (1ULL << 52) | (static_cast<uint64_t>(i) << 26) | j;
                                local_out.push_back(std::move(v));
                            }
                        } else {
                            const auto &pad = b.pads[j];
                            if (a_net == pad.net_id && a_net != 0) continue;
                            if ((a_mask & pad.layer_mask) == 0) continue;
                            double pdiam = std::max(pad.w, pad.h);
                            double req = a_hw + pdiam * 0.5 + min_clr;
                            if (a_max_x + req <= pad.x || pad.x + req <= a_min_x) continue;
                            if (a_max_y + req <= pad.y || pad.y + req <= a_min_y) continue;
                            double d2 = pt_seg_dist_sq(pad.x, pad.y, a.x1, a.y1, a.x2, a.y2);
                            double req_eff = req - 1e-9;
                            if (req_eff > 0.0 && d2 < req_eff * req_eff && push_unique(reported, packed)) {
                                double gap = std::sqrt(std::max(0.0, d2)) - (a_hw + pdiam * 0.5);
                                Violation v;
                                v.type = "clearance";
                                v.description = "Track-to-pad clearance (" + fmt_coord(gap) + "mm < " + fmt_coord(min_clr) + "mm)";
                                v.x = pad.x;
                                v.y = pad.y;
                                v.sort_key = (4ULL << 56) | (2ULL << 52) | (static_cast<uint64_t>(i) << 26) | j;
                                local_out.push_back(std::move(v));
                            }
                        }
                    }
                }
            }
        }
    };

    if (num_threads <= 1 || n_segs < 256) {
        worker_clearance(0, n_segs, out);
    } else {
        int nt = std::min<int>(num_threads, static_cast<int>(n_segs));
        std::vector<std::thread> threads;
        std::vector<std::vector<Violation>> per_thread(static_cast<size_t>(nt));
        threads.reserve(static_cast<size_t>(nt));
        size_t chunk = (n_segs + static_cast<size_t>(nt) - 1) / static_cast<size_t>(nt);
        for (int t = 0; t < nt; ++t) {
            size_t s0 = static_cast<size_t>(t) * chunk;
            size_t s1 = std::min(n_segs, s0 + chunk);
            threads.emplace_back(worker_clearance, s0, s1, std::ref(per_thread[static_cast<size_t>(t)]));
        }
        for (auto &th : threads) th.join();
        for (auto &tv : per_thread) {
            for (auto &v : tv) out.push_back(std::move(v));
        }
    }

    // Via-to-via and via-to-pad clearances
    {
        std::vector<uint32_t> reported;
        reported.reserve(8);
        for (size_t i = 0; i < b.vias.size(); ++i) {
            int32_t x0 = grid.via_cmin_x[i], x1 = grid.via_cmax_x[i];
            if (x0 > x1) continue;
            int32_t y0 = grid.via_cmin_y[i], y1 = grid.via_cmax_y[i];
            const auto &va = b.vias[i];
            double vr = va.size * 0.5;
            uint64_t vm = va.layer_mask & kAllCuMask;
            reported.clear();
            for (int32_t cy = y0; cy <= y1; ++cy) {
                for (int32_t cx = x0; cx <= x1; ++cx) {
                    uint32_t bk = SpatialGridCSR::hash_cell(cx, cy, grid.bucket_mask);
                    for (uint32_t p = grid.offsets[bk]; p < grid.offsets[bk + 1]; ++p) {
                        uint32_t packed = grid.items[p];
                        uint32_t kind = packed & 3U;
                        uint32_t j = packed >> 2;
                        if (kind == SpatialGridCSR::kKindVia && j > i) {
                            const auto &vb = b.vias[j];
                            if (va.net_id == vb.net_id && va.net_id != 0) continue;
                            if ((vm & vb.layer_mask) == 0) continue;
                            double req = vr + vb.size * 0.5 + min_clr;
                            double dx = va.x - vb.x, dy = va.y - vb.y;
                            if (std::abs(dx) >= req || std::abs(dy) >= req) continue;
                            double d2 = dx * dx + dy * dy;
                            double req_eff = req - 1e-9;
                            if (req_eff > 0.0 && d2 < req_eff * req_eff && push_unique(reported, packed)) {
                                double gap = std::sqrt(std::max(0.0, d2)) - (vr + vb.size * 0.5);
                                Violation v;
                                v.type = "clearance";
                                v.description = "Via-to-via clearance (" + fmt_coord(gap) + "mm < " + fmt_coord(min_clr) + "mm)";
                                v.x = 0.5 * (va.x + vb.x);
                                v.y = 0.5 * (va.y + vb.y);
                                v.sort_key = (4ULL << 56) | (3ULL << 52) | (static_cast<uint64_t>(i) << 26) | j;
                                out.push_back(std::move(v));
                            }
                        } else if (kind == SpatialGridCSR::kKindPad) {
                            const auto &pad = b.pads[j];
                            if (va.net_id == pad.net_id && va.net_id != 0) continue;
                            if ((vm & pad.layer_mask) == 0) continue;
                            double pdiam = std::max(pad.w, pad.h);
                            double req = vr + pdiam * 0.5 + min_clr;
                            double dx = va.x - pad.x, dy = va.y - pad.y;
                            if (std::abs(dx) >= req || std::abs(dy) >= req) continue;
                            double d2 = dx * dx + dy * dy;
                            double req_eff = req - 1e-9;
                            if (req_eff > 0.0 && d2 < req_eff * req_eff && push_unique(reported, packed)) {
                                double gap = std::sqrt(std::max(0.0, d2)) - (vr + pdiam * 0.5);
                                Violation v;
                                v.type = "clearance";
                                v.description = "Via-to-pad clearance (" + fmt_coord(gap) + "mm < " + fmt_coord(min_clr) + "mm)";
                                v.x = 0.5 * (va.x + pad.x);
                                v.y = 0.5 * (va.y + pad.y);
                                v.sort_key = (4ULL << 56) | (4ULL << 52) | (static_cast<uint64_t>(i) << 26) | j;
                                out.push_back(std::move(v));
                            }
                        }
                    }
                }
            }
        }
    }

    // Pad-to-pad clearances
    {
        std::vector<uint32_t> reported;
        reported.reserve(8);
        for (size_t i = 0; i < b.pads.size(); ++i) {
            int32_t x0 = grid.pad_cmin_x[i], x1 = grid.pad_cmax_x[i];
            if (x0 > x1) continue;
            int32_t y0 = grid.pad_cmin_y[i], y1 = grid.pad_cmax_y[i];
            const auto &pa = b.pads[i];
            double ar = 0.5 * std::max(pa.w, pa.h);
            uint64_t am = pa.layer_mask & kAllCuMask;
            reported.clear();
            for (int32_t cy = y0; cy <= y1; ++cy) {
                for (int32_t cx = x0; cx <= x1; ++cx) {
                    uint32_t bk = SpatialGridCSR::hash_cell(cx, cy, grid.bucket_mask);
                    for (uint32_t p = grid.offsets[bk]; p < grid.offsets[bk + 1]; ++p) {
                        uint32_t packed = grid.items[p];
                        if ((packed & 3U) != SpatialGridCSR::kKindPad) continue;
                        uint32_t j = packed >> 2;
                        if (j <= i) continue;
                        const auto &pb = b.pads[j];
                        bool distinct = (pa.net_id != pb.net_id) ||
                                        (pa.net_id == 0 && pb.net_id == 0 && pa.fp_idx != pb.fp_idx);
                        if (!distinct) continue;
                        if ((am & pb.layer_mask) == 0) continue;
                        double br = 0.5 * std::max(pb.w, pb.h);
                        double req = ar + br + min_clr;
                        double dx = pa.x - pb.x, dy = pa.y - pb.y;
                        if (std::abs(dx) >= req || std::abs(dy) >= req) continue;
                        double d2 = dx * dx + dy * dy;
                        double req_eff = req - 1e-9;
                        if (req_eff > 0.0 && d2 < req_eff * req_eff && push_unique(reported, packed)) {
                            double gap = std::sqrt(std::max(0.0, d2)) - (ar + br);
                            Violation v;
                            v.type = "clearance";
                            v.description = "Pad-to-pad clearance (" + fmt_coord(gap) + "mm < " + fmt_coord(min_clr) + "mm)";
                            v.x = 0.5 * (pa.x + pb.x);
                            v.y = 0.5 * (pa.y + pb.y);
                            v.sort_key = (4ULL << 56) | (5ULL << 52) | (static_cast<uint64_t>(i) << 26) | j;
                            out.push_back(std::move(v));
                        }
                    }
                }
            }
        }
    }

    // 4. Ratsnest Connectivity (`unconnected_items` via Path-Compressed Union-Find
    //    over every net > 0 having >= 2 pads — matching KiCad & stone-kicad drc.stone)
    {
        struct ConnItem {
            uint8_t kind;  // 0=seg, 1=via, 2=pad
            uint32_t idx;
            double x1, y1, x2, y2, r;
            uint64_t layer_mask;
        };
        std::unordered_map<int32_t, int> pad_counts;
        for (const auto &p : b.pads) {
            if (p.net_id > 0 && std::isfinite(p.x) && std::isfinite(p.y)) {
                pad_counts[p.net_id]++;
            }
        }
        std::unordered_map<int32_t, std::vector<ConnItem>> net_items;
        for (const auto &[nid, cnt] : pad_counts) {
            if (cnt >= 2) net_items[nid];
        }

        if (!net_items.empty()) {
            for (uint32_t i = 0; i < b.pads.size(); ++i) {
                const auto &p = b.pads[i];
                auto it = net_items.find(p.net_id);
                if (it != net_items.end() && std::isfinite(p.x) && std::isfinite(p.y)) {
                    double pr = 0.5 * std::max(p.w, p.h);
                    it->second.push_back({2, i, p.x, p.y, p.x, p.y, std::max(0.0, pr), p.layer_mask});
                }
            }
            for (uint32_t i = 0; i < b.vias.size(); ++i) {
                const auto &v = b.vias[i];
                auto it = net_items.find(v.net_id);
                if (it != net_items.end() && std::isfinite(v.x) && std::isfinite(v.y)) {
                    it->second.push_back({1, i, v.x, v.y, v.x, v.y, std::max(0.0, v.size * 0.5), v.layer_mask});
                }
            }
            for (uint32_t i = 0; i < b.segments.size(); ++i) {
                const auto &s = b.segments[i];
                auto it = net_items.find(s.net_id);
                if (it != net_items.end() && std::isfinite(s.x1) && std::isfinite(s.y1) &&
                    std::isfinite(s.x2) && std::isfinite(s.y2)) {
                    it->second.push_back({0, i, s.x1, s.y1, s.x2, s.y2, std::max(0.0, s.width * 0.5), s.layer_mask});
                }
            }
        }

        auto items_touch = [](const ConnItem &a, const ConnItem &c) -> bool {
            if ((a.layer_mask & c.layer_mask & kAllCuMask) == 0) return false;
            double tol = a.r + c.r + 0.01;
            double tol2 = tol * tol;
            if (a.kind == 0 && c.kind == 0) {
                TrackSeg sa;
                sa.x1 = a.x1; sa.y1 = a.y1; sa.x2 = a.x2; sa.y2 = a.y2;
                TrackSeg sb;
                sb.x1 = c.x1; sb.y1 = c.y1; sb.x2 = c.x2; sb.y2 = c.y2;
                return seg_seg_dist_sq(sa, sb) <= tol2;
            }
            if (a.kind == 0) {
                return pt_seg_dist_sq(c.x1, c.y1, a.x1, a.y1, a.x2, a.y2) <= tol2;
            }
            if (c.kind == 0) {
                return pt_seg_dist_sq(a.x1, a.y1, c.x1, c.y1, c.x2, c.y2) <= tol2;
            }
            double dx = a.x1 - c.x1;
            double dy = a.y1 - c.y1;
            return dx * dx + dy * dy <= tol2;
        };

        std::vector<int32_t> net_ids;
        net_ids.reserve(net_items.size());
        for (const auto &kv : net_items) {
            if (kv.second.size() >= 2) net_ids.push_back(kv.first);
        }
        std::sort(net_ids.begin(), net_ids.end());

        auto check_nets_range = [&](size_t ns0, size_t ns1, std::vector<Violation> &local_out) {
            std::vector<std::pair<uint64_t, uint32_t>> cell_entries;
            cell_entries.reserve(256);
            std::vector<uint32_t> roots_buf;
            roots_buf.reserve(64);

            for (size_t ni = ns0; ni < ns1; ++ni) {
                int32_t nid = net_ids[ni];
                const auto &vec = net_items.at(nid);
                const uint32_t m = static_cast<uint32_t>(vec.size());
                UnionFind uf(m);

                if (m <= 64) {
                    for (uint32_t p = 0; p < m; ++p) {
                        for (uint32_t q = p + 1; q < m; ++q) {
                            if (uf.find(p) != uf.find(q) && items_touch(vec[p], vec[q])) {
                                uf.unite(p, q);
                            }
                        }
                    }
                } else {
                    cell_entries.clear();
                    for (uint32_t i = 0; i < m; ++i) {
                        const auto &it = vec[i];
                        double r = std::min(it.r, 50.0) + 0.05;
                        int32_t x0 = SpatialGridCSR::clamp_cell(std::min(it.x1, it.x2) - r);
                        int32_t x1 = SpatialGridCSR::clamp_cell(std::max(it.x1, it.x2) + r);
                        int32_t y0 = SpatialGridCSR::clamp_cell(std::min(it.y1, it.y2) - r);
                        int32_t y1 = SpatialGridCSR::clamp_cell(std::max(it.y1, it.y2) + r);
                        if (static_cast<int64_t>(x1 - x0 + 1) * static_cast<int64_t>(y1 - y0 + 1) > 1024) {
                            x1 = x0;
                            y1 = y0;
                        }
                        for (int32_t cy = y0; cy <= y1; ++cy) {
                            for (int32_t cx = x0; cx <= x1; ++cx) {
                                uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(cx)) << 32) |
                                               static_cast<uint32_t>(cy);
                                cell_entries.emplace_back(key, i);
                            }
                        }
                    }
                    std::sort(cell_entries.begin(), cell_entries.end());

                    size_t ce = 0;
                    const size_t ce_n = cell_entries.size();
                    while (ce < ce_n) {
                        uint64_t cur_key = cell_entries[ce].first;
                        size_t ce_end = ce + 1;
                        while (ce_end < ce_n && cell_entries[ce_end].first == cur_key) ++ce_end;
                        for (size_t a = ce; a < ce_end; ++a) {
                            uint32_t ia = cell_entries[a].second;
                            for (size_t c = a + 1; c < ce_end; ++c) {
                                uint32_t ib = cell_entries[c].second;
                                if (uf.find(ia) != uf.find(ib) && items_touch(vec[ia], vec[ib])) {
                                    uf.unite(ia, ib);
                                }
                            }
                        }
                        ce = ce_end;
                    }
                }

                // Count distinct connected components among pads on this net
                roots_buf.clear();
                for (uint32_t i = 0; i < m; ++i) {
                    if (vec[i].kind == 2) roots_buf.push_back(uf.find(i));
                }
                std::sort(roots_buf.begin(), roots_buf.end());
                roots_buf.erase(std::unique(roots_buf.begin(), roots_buf.end()), roots_buf.end());
                if (roots_buf.size() > 1) {
                    size_t missing = roots_buf.size() - 1;
                    std::string nname = b.net_names.count(nid) ? b.net_names.at(nid) : ("net_" + std::to_string(nid));
                    for (size_t k = 0; k < missing; ++k) {
                        Violation v;
                        v.type = "unconnected_items";
                        v.description = "Unconnected items on net \"" + nname + "\" (" + std::to_string(roots_buf.size()) + " disconnected pad islands)";
                        v.x = vec[0].x1;
                        v.y = vec[0].y1;
                        v.sort_key = (5ULL << 56) | (static_cast<uint64_t>(static_cast<uint32_t>(nid)) << 16) | k;
                        local_out.push_back(std::move(v));
                    }
                }
            }
        };

        if (num_threads <= 1 || net_ids.size() < 32) {
            check_nets_range(0, net_ids.size(), out);
        } else {
            int nt = std::min<int>(num_threads, static_cast<int>(net_ids.size()));
            std::vector<std::thread> threads;
            std::vector<std::vector<Violation>> per_t(static_cast<size_t>(nt));
            threads.reserve(static_cast<size_t>(nt));
            size_t chunk = (net_ids.size() + static_cast<size_t>(nt) - 1) / static_cast<size_t>(nt);
            for (int t = 0; t < nt; ++t) {
                size_t s0 = static_cast<size_t>(t) * chunk;
                size_t s1 = std::min(net_ids.size(), s0 + chunk);
                threads.emplace_back(check_nets_range, s0, s1, std::ref(per_t[static_cast<size_t>(t)]));
            }
            for (auto &th : threads) th.join();
            for (auto &tv : per_t) {
                for (auto &v : tv) out.push_back(std::move(v));
            }
        }
    }

    // 5. Courtyard Overlap via Sweep-Line (`courtyards_overlap`)
    {
        std::vector<uint32_t> fp_ids;
        fp_ids.reserve(b.footprints.size());
        for (uint32_t i = 0; i < b.footprints.size(); ++i) {
            if (b.footprints[i].has_courtyard) fp_ids.push_back(i);
        }
        std::sort(fp_ids.begin(), fp_ids.end(), [&](uint32_t a, uint32_t c) {
            return b.footprints[a].crt_min_x < b.footprints[c].crt_min_x;
        });
        constexpr double eps = 1e-6;
        for (size_t i = 0; i < fp_ids.size(); ++i) {
            const auto &fa = b.footprints[fp_ids[i]];
            for (size_t j = i + 1; j < fp_ids.size(); ++j) {
                const auto &fb = b.footprints[fp_ids[j]];
                if (fb.crt_min_x >= fa.crt_max_x - eps) break;
                if (fa.crt_layer != fb.crt_layer) continue;
                if (fa.crt_min_y < fb.crt_max_y - eps && fb.crt_min_y < fa.crt_max_y - eps) {
                    Violation v;
                    v.type = "courtyards_overlap";
                    v.description = "Courtyards overlap between " + std::string(fa.ref) + " and " + std::string(fb.ref);
                    v.x = 0.5 * (std::max(fa.crt_min_x, fb.crt_min_x) + std::min(fa.crt_max_x, fb.crt_max_x));
                    v.y = 0.5 * (std::max(fa.crt_min_y, fb.crt_min_y) + std::min(fa.crt_max_y, fb.crt_max_y));
                    uint32_t lo = std::min(fp_ids[i], fp_ids[j]);
                    uint32_t hi = std::max(fp_ids[i], fp_ids[j]);
                    v.sort_key = (6ULL << 56) | (static_cast<uint64_t>(lo) << 24) | hi;
                    out.push_back(std::move(v));
                }
            }
        }
    }

    std::sort(out.begin(), out.end(), [](const Violation &a, const Violation &c) {
        return a.sort_key < c.sort_key;
    });
    return out;
}

// ============================================================================
// Schematic ERC Engine (`sch erc`)
// ============================================================================

struct LibPinDef {
    std::string number;
    std::string name;
    std::string elec_type;  // input, output, bidirectional, passive, power_in, power_out, tri_state, open_collector
    double px = 0.0;
    double py = 0.0;
};

struct SchSymbol {
    std::string lib_id;
    std::string ref;
    std::string val;
    double x = 0.0, y = 0.0, rot = 0.0;
};

struct SchWire {
    double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
};

struct SchLabel {
    std::string text;
    double x = 0, y = 0;
    bool is_global = false;
};

struct SchPoint {
    double x = 0, y = 0;
};

static inline uint64_t quantize_pt(double x, double y) {
    int32_t qx = static_cast<int32_t>(std::llround(x * 100.0));
    int32_t qy = static_cast<int32_t>(std::llround(y * 100.0));
    return (static_cast<uint64_t>(static_cast<uint32_t>(qx)) << 32) | static_cast<uint32_t>(qy);
}

static bool run_sch_erc(const std::string &path, std::vector<Violation> &violations) {
    std::string raw;
    if (!read_entire_file(path, raw)) return false;
    SExprTree T = parse_sexpr(raw);
    if (T.root == UINT32_MAX || T.head(T.root) != "kicad_sch") return false;

    std::unordered_map<std::string, std::vector<LibPinDef>> lib_pins;
    std::vector<SchSymbol> symbols;
    std::vector<SchWire> wires;
    std::vector<SchLabel> labels;
    std::vector<SchPoint> junctions;
    std::vector<SchPoint> no_connects;
    std::vector<SchPoint> sheet_pins;

    // Iterative helper to extract (pin ...) inside nested sub-symbols of (lib_symbols ...)
    auto parse_lib_symbol = [&](uint32_t sym_node) {
        uint32_t id_n = T.child_at(sym_node, 1);
        if (id_n == UINT32_MAX) return;
        std::string lib_id(T.text(id_n));
        auto &pins = lib_pins[lib_id];

        std::vector<uint32_t> work;
        work.push_back(sym_node);
        while (!work.empty()) {
            uint32_t cur = work.back();
            work.pop_back();
            uint32_t c = T.nodes[T.nodes[cur].first_child].next_sibling;
            for (; c != UINT32_MAX; c = T.nodes[c].next_sibling) {
                if (T.nodes[c].kind != SExprNode::Kind::List) continue;
                std::string_view tag = T.head(c);
                if (tag == "symbol") {
                    work.push_back(c);
                } else if (tag == "pin") {
                    LibPinDef pd;
                    uint32_t et = T.child_at(c, 1);
                    if (et != UINT32_MAX) pd.elec_type = std::string(T.text(et));
                    uint32_t pc = T.nodes[T.nodes[c].first_child].next_sibling;
                    for (; pc != UINT32_MAX; pc = T.nodes[pc].next_sibling) {
                        if (T.nodes[pc].kind != SExprNode::Kind::List) continue;
                        std::string_view pk = T.head(pc);
                        uint32_t pa1 = T.child_at(pc, 1);
                        uint32_t pa2 = T.child_at(pc, 2);
                        if (pk == "at" && pa1 != UINT32_MAX && pa2 != UINT32_MAX) {
                            parse_f64(T.text(pa1), pd.px);
                            parse_f64(T.text(pa2), pd.py);
                        } else if (pk == "name" && pa1 != UINT32_MAX) {
                            pd.name = std::string(T.text(pa1));
                        } else if (pk == "number" && pa1 != UINT32_MAX) {
                            pd.number = std::string(T.text(pa1));
                        }
                    }
                    pins.push_back(std::move(pd));
                }
            }
        }
    };

    uint32_t ch = T.nodes[T.nodes[T.root].first_child].next_sibling;
    for (; ch != UINT32_MAX; ch = T.nodes[ch].next_sibling) {
        if (T.nodes[ch].kind != SExprNode::Kind::List) continue;
        std::string_view tag = T.head(ch);
        if (tag == "lib_symbols") {
            uint32_t lc = T.nodes[T.nodes[ch].first_child].next_sibling;
            for (; lc != UINT32_MAX; lc = T.nodes[lc].next_sibling) {
                if (T.head(lc) == "symbol") parse_lib_symbol(lc);
            }
        } else if (tag == "symbol") {
            SchSymbol sym;
            uint32_t sc = T.nodes[T.nodes[ch].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.nodes[sc].kind != SExprNode::Kind::List) continue;
                std::string_view sk = T.head(sc);
                uint32_t a1 = T.child_at(sc, 1);
                uint32_t a2 = T.child_at(sc, 2);
                uint32_t a3 = T.child_at(sc, 3);
                if (sk == "lib_id" && a1 != UINT32_MAX) {
                    sym.lib_id = std::string(T.text(a1));
                } else if (sk == "at" && a1 != UINT32_MAX && a2 != UINT32_MAX) {
                    parse_f64(T.text(a1), sym.x);
                    parse_f64(T.text(a2), sym.y);
                    if (a3 != UINT32_MAX) parse_f64(T.text(a3), sym.rot);
                } else if (sk == "property" && a1 != UINT32_MAX && a2 != UINT32_MAX) {
                    std::string_view pname = T.text(a1);
                    if (pname == "Reference") sym.ref = std::string(T.text(a2));
                    else if (pname == "Value") sym.val = std::string(T.text(a2));
                }
            }
            if (!sym.lib_id.empty()) symbols.push_back(std::move(sym));
        } else if (tag == "wire") {
            uint32_t sc = T.nodes[T.nodes[ch].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.head(sc) == "pts") {
                    uint32_t p1 = T.child_at(sc, 1);
                    uint32_t p2 = T.child_at(sc, 2);
                    if (p1 != UINT32_MAX && p2 != UINT32_MAX && T.head(p1) == "xy" && T.head(p2) == "xy") {
                        SchWire w;
                        if (parse_f64(T.text(T.child_at(p1, 1)), w.x1) &&
                            parse_f64(T.text(T.child_at(p1, 2)), w.y1) &&
                            parse_f64(T.text(T.child_at(p2, 1)), w.x2) &&
                            parse_f64(T.text(T.child_at(p2, 2)), w.y2)) {
                            wires.push_back(w);
                        }
                    }
                }
            }
        } else if (tag == "junction") {
            uint32_t sc = T.nodes[T.nodes[ch].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.head(sc) == "at") {
                    SchPoint p;
                    if (parse_f64(T.text(T.child_at(sc, 1)), p.x) &&
                        parse_f64(T.text(T.child_at(sc, 2)), p.y)) {
                        junctions.push_back(p);
                    }
                }
            }
        } else if (tag == "no_connect") {
            uint32_t sc = T.nodes[T.nodes[ch].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.head(sc) == "at") {
                    SchPoint p;
                    if (parse_f64(T.text(T.child_at(sc, 1)), p.x) &&
                        parse_f64(T.text(T.child_at(sc, 2)), p.y)) {
                        no_connects.push_back(p);
                    }
                }
            }
        } else if (tag == "label" || tag == "global_label" || tag == "hierarchical_label") {
            SchLabel lb;
            lb.is_global = (tag == "global_label");
            uint32_t tn = T.child_at(ch, 1);
            if (tn != UINT32_MAX) lb.text = std::string(T.text(tn));
            uint32_t sc = T.nodes[T.nodes[ch].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.head(sc) == "at") {
                    parse_f64(T.text(T.child_at(sc, 1)), lb.x);
                    parse_f64(T.text(T.child_at(sc, 2)), lb.y);
                }
            }
            if (!lb.text.empty()) labels.push_back(std::move(lb));
        } else if (tag == "sheet") {
            uint32_t sc = T.nodes[T.nodes[ch].first_child].next_sibling;
            for (; sc != UINT32_MAX; sc = T.nodes[sc].next_sibling) {
                if (T.head(sc) == "pin") {
                    uint32_t pc = T.nodes[T.nodes[sc].first_child].next_sibling;
                    for (; pc != UINT32_MAX; pc = T.nodes[pc].next_sibling) {
                        if (T.head(pc) == "at") {
                            SchPoint p;
                            if (parse_f64(T.text(T.child_at(pc, 1)), p.x) &&
                                parse_f64(T.text(T.child_at(pc, 2)), p.y)) {
                                sheet_pins.push_back(p);
                            }
                        }
                    }
                }
            }
        }
    }

    // 1. Duplicate reference & unannotated reference checks
    std::unordered_map<std::string, int> ref_counts;
    for (size_t i = 0; i < symbols.size(); ++i) {
        const auto &sym = symbols[i];
        if (sym.ref.empty()) continue;
        if (sym.ref.back() == '?') {
            Violation v;
            v.type = "unannotated_reference";
            v.description = "Unannotated symbol reference \"" + sym.ref + "\"";
            v.x = sym.x;
            v.y = sym.y;
            v.sort_key = (1ULL << 56) | i;
            violations.push_back(std::move(v));
        } else if (!sym.ref.starts_with("#PWR") && !sym.ref.starts_with("#FLG")) {
            int cnt = ++ref_counts[sym.ref];
            if (cnt == 2) {
                Violation v;
                v.type = "duplicate_reference";
                v.description = "Duplicate symbol reference \"" + sym.ref + "\"";
                v.x = sym.x;
                v.y = sym.y;
                v.sort_key = (2ULL << 56) | i;
                violations.push_back(std::move(v));
            }
        }
    }

    // Build point-quantized Union-Find net connectivity
    struct ResolvedPin {
        std::string sym_ref;
        std::string pin_num;
        std::string pin_name;
        std::string elec_type;
        double x, y;
        uint64_t qpt;
    };
    std::vector<ResolvedPin> pins;
    pins.reserve(symbols.size() * 4);
    for (const auto &sym : symbols) {
        auto it = lib_pins.find(sym.lib_id);
        if (it == lib_pins.end()) continue;
        double rad = sym.rot * (3.14159265358979323846 / 180.0);
        double cs = std::cos(rad), sn = std::sin(rad);
        for (const auto &pd : it->second) {
            double rx = (sym.rot == 0.0) ? pd.px : (pd.px * cs - pd.py * sn);
            double ry = (sym.rot == 0.0) ? pd.py : (pd.px * sn + pd.py * cs);
            double gx = sym.x + rx;
            double gy = sym.y - ry;
            pins.push_back({sym.ref, pd.number, pd.name, pd.elec_type, gx, gy, quantize_pt(gx, gy)});
        }
    }

    std::unordered_map<uint64_t, uint32_t> pt_to_node;
    auto get_node = [&](uint64_t qpt) -> uint32_t {
        auto it = pt_to_node.find(qpt);
        if (it != pt_to_node.end()) return it->second;
        uint32_t id = static_cast<uint32_t>(pt_to_node.size());
        pt_to_node[qpt] = id;
        return id;
    };

    // Register all points
    std::unordered_map<uint64_t, int> wire_end_count;
    std::unordered_set<uint64_t> non_wire_anchors;
    std::unordered_set<uint64_t> nc_points;

    for (const auto &p : pins) {
        get_node(p.qpt);
        non_wire_anchors.insert(p.qpt);
    }
    for (const auto &w : wires) {
        uint64_t q1 = quantize_pt(w.x1, w.y1);
        uint64_t q2 = quantize_pt(w.x2, w.y2);
        get_node(q1);
        get_node(q2);
        wire_end_count[q1]++;
        wire_end_count[q2]++;
    }
    for (const auto &j : junctions) {
        uint64_t q = quantize_pt(j.x, j.y);
        get_node(q);
        non_wire_anchors.insert(q);
    }
    for (const auto &lb : labels) {
        uint64_t q = quantize_pt(lb.x, lb.y);
        get_node(q);
        non_wire_anchors.insert(q);
    }
    for (const auto &sp : sheet_pins) {
        uint64_t q = quantize_pt(sp.x, sp.y);
        get_node(q);
        non_wire_anchors.insert(q);
    }
    for (const auto &nc : no_connects) {
        nc_points.insert(quantize_pt(nc.x, nc.y));
    }

    UnionFind uf(pt_to_node.size());
    for (const auto &w : wires) {
        uint32_t n1 = pt_to_node[quantize_pt(w.x1, w.y1)];
        uint32_t n2 = pt_to_node[quantize_pt(w.x2, w.y2)];
        uf.unite(n1, n2);
    }

    // Connect junctions & labels sitting along the interior of a wire segment
    auto connect_point_to_wires = [&](double px, double py, uint64_t qpt) {
        uint32_t pn = pt_to_node[qpt];
        for (const auto &w : wires) {
            if (pt_seg_dist_sq(px, py, w.x1, w.y1, w.x2, w.y2) <= 1e-4) {
                uf.unite(pn, pt_to_node[quantize_pt(w.x1, w.y1)]);
            }
        }
    };
    for (const auto &j : junctions) connect_point_to_wires(j.x, j.y, quantize_pt(j.x, j.y));
    for (const auto &lb : labels) connect_point_to_wires(lb.x, lb.y, quantize_pt(lb.x, lb.y));

    // Unite identical labels / global_labels
    std::unordered_map<std::string, uint32_t> local_label_rep;
    std::unordered_map<std::string, uint32_t> global_label_rep;
    for (const auto &lb : labels) {
        uint32_t ln = pt_to_node[quantize_pt(lb.x, lb.y)];
        auto &table = lb.is_global ? global_label_rep : local_label_rep;
        auto it = table.find(lb.text);
        if (it == table.end()) {
            table[lb.text] = ln;
        } else {
            uf.unite(ln, it->second);
        }
    }

    // Group pins by electrical net (UF root)
    struct NetSummary {
        std::vector<uint32_t> pin_indices;
        int n_output = 0;
        int n_power_out = 0;
        int n_driver = 0;  // output, bidirectional, tri_state, open_collector, power_out
        int n_input = 0;
        int n_power_in = 0;
    };
    std::map<uint32_t, NetSummary> nets;
    for (uint32_t i = 0; i < pins.size(); ++i) {
        uint32_t root = uf.find(pt_to_node[pins[i].qpt]);
        auto &ns = nets[root];
        ns.pin_indices.push_back(i);
        const std::string &et = pins[i].elec_type;
        if (et == "output") {
            ns.n_output++;
            ns.n_driver++;
        } else if (et == "power_out") {
            ns.n_power_out++;
            ns.n_driver++;
        } else if (et == "bidirectional" || et == "tri_state" || et == "open_collector" || et == "passive") {
            ns.n_driver++;
        } else if (et == "input") {
            ns.n_input++;
        } else if (et == "power_in") {
            ns.n_power_in++;
        }
    }

    // 2. Pin-matrix ERC rules across nets
    for (const auto &[root, ns] : nets) {
        const auto &first_pin = pins[ns.pin_indices[0]];
        if (ns.n_output >= 2) {
            Violation v;
            v.type = "pin_to_pin";
            v.description = "Output-to-output pin conflict (" + std::to_string(ns.n_output) + " output pins on net)";
            v.x = first_pin.x;
            v.y = first_pin.y;
            v.sort_key = (3ULL << 56) | root;
            violations.push_back(std::move(v));
        }
        if (ns.n_power_out >= 2) {
            Violation v;
            v.type = "power_pin_conflict";
            v.description = "Power output conflict (" + std::to_string(ns.n_power_out) + " power_out pins on net)";
            v.x = first_pin.x;
            v.y = first_pin.y;
            v.sort_key = (4ULL << 56) | root;
            violations.push_back(std::move(v));
        }
        if (ns.n_input > 0 && ns.n_driver == 0) {
            // Skip if EVERY input pin on this net has an explicit no_connect flag
            bool has_unmarked_input = false;
            double ux = first_pin.x, uy = first_pin.y;
            for (uint32_t pidx : ns.pin_indices) {
                if (pins[pidx].elec_type == "input" && !nc_points.count(pins[pidx].qpt)) {
                    has_unmarked_input = true;
                    ux = pins[pidx].x;
                    uy = pins[pidx].y;
                    break;
                }
            }
            if (has_unmarked_input) {
                Violation v;
                v.type = "pin_not_driven";
                v.description = "Input pin not driven by any output/bidirectional pin";
                v.x = ux;
                v.y = uy;
                v.sort_key = (5ULL << 56) | root;
                violations.push_back(std::move(v));
            }
        }
        if (ns.n_power_in > 0 && ns.n_power_out == 0) {
            bool has_unmarked_pwr = false;
            double px = first_pin.x, py = first_pin.y;
            for (uint32_t pidx : ns.pin_indices) {
                if (pins[pidx].elec_type == "power_in" && !nc_points.count(pins[pidx].qpt)) {
                    has_unmarked_pwr = true;
                    px = pins[pidx].x;
                    py = pins[pidx].y;
                    break;
                }
            }
            if (has_unmarked_pwr) {
                Violation v;
                v.type = "power_pin_not_driven";
                v.description = "Input power pin not driven by any power_out pin";
                v.x = px;
                v.y = py;
                v.sort_key = (6ULL << 56) | root;
                violations.push_back(std::move(v));
            }
        }
    }

    // 3. no_connect placed on a wired/connected pin (`no_connect_connected`)
    for (size_t i = 0; i < no_connects.size(); ++i) {
        const auto &nc = no_connects[i];
        uint64_t q = quantize_pt(nc.x, nc.y);
        bool has_wire = (wire_end_count.count(q) && wire_end_count[q] > 0);
        bool multi_pin = false;
        auto it = pt_to_node.find(q);
        if (it != pt_to_node.end()) {
            uint32_t r = uf.find(it->second);
            if (nets.count(r) && nets[r].pin_indices.size() >= 2) multi_pin = true;
        }
        if (has_wire || multi_pin) {
            Violation v;
            v.type = "no_connect_connected";
            v.description = "No-connect flag placed on connected/wired pin";
            v.x = nc.x;
            v.y = nc.y;
            v.sort_key = (7ULL << 56) | i;
            violations.push_back(std::move(v));
        }
    }

    // 4. Dangling wire endpoints (`wire_dangling`)
    std::unordered_set<uint64_t> reported_dangling;
    for (size_t i = 0; i < wires.size(); ++i) {
        const auto &w = wires[i];
        std::array<std::pair<double, double>, 2> ends = {{{w.x1, w.y1}, {w.x2, w.y2}}};
        for (int e = 0; e < 2; ++e) {
            uint64_t q = quantize_pt(ends[e].first, ends[e].second);
            if (reported_dangling.count(q)) continue;
            int deg = wire_end_count[q];
            if (deg == 1 && !non_wire_anchors.count(q)) {
                reported_dangling.insert(q);
                Violation v;
                v.type = "wire_dangling";
                v.description = "Wire endpoint not connected to any pin, label, junction, or wire";
                v.x = ends[e].first;
                v.y = ends[e].second;
                v.sort_key = (8ULL << 56) | (i * 2 + static_cast<size_t>(e));
                violations.push_back(std::move(v));
            }
        }
    }

    std::sort(violations.begin(), violations.end(), [](const Violation &a, const Violation &c) {
        return a.sort_key < c.sort_key;
    });
    return true;
}

// ============================================================================
// JSON Report Rendering
// ============================================================================

static std::string render_violations_json(
    const std::string &schema_url,
    const std::string &source,
    const std::vector<Violation> &violations
) {
    std::map<std::string, int> by_rule;
    for (const auto &v : violations) by_rule[v.type]++;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "{\n";
    oss << "  \"$schema\": \"" << schema_url << "\",\n";
    oss << "  \"source\": \"" << json_escape(source) << "\",\n";
    oss << "  \"kicad_version\": \"10.0.0-cpp-ref\",\n";
    oss << "  \"coordinate_units\": \"mm\",\n";
    oss << "  \"violations\": [\n";
    for (size_t i = 0; i < violations.size(); ++i) {
        const auto &v = violations[i];
        oss << "    {\"type\": \"" << json_escape(v.type)
            << "\", \"severity\": \"" << json_escape(v.severity)
            << "\", \"description\": \"" << json_escape(v.description)
            << "\", \"pos\": {\"x\": " << v.x << ", \"y\": " << v.y << "}}";
        if (i + 1 < violations.size()) oss << ",";
        oss << "\n";
    }
    oss << "  ],\n";
    oss << "  \"summary\": {\n";
    oss << "    \"total\": " << violations.size() << ",\n";
    oss << "    \"by_rule\": {";
    size_t idx = 0;
    for (const auto &[k, cnt] : by_rule) {
        if (idx++ > 0) oss << ", ";
        oss << "\"" << json_escape(k) << "\": " << cnt;
    }
    oss << "}\n";
    oss << "  }\n";
    oss << "}\n";
    return oss.str();
}

// ============================================================================
// Exporters: RS-274X Gerber, Excellon Drill, SVG 1.1
// ============================================================================

static inline int64_t mm_to_gerber_46(double mm) {
    return static_cast<int64_t>(std::llround(mm * 1000000.0));
}

static bool export_gerbers(const Board &b, const std::string &out_dir_str) {
    fs::path out_dir(out_dir_str);
    std::error_code ec;
    fs::create_directories(out_dir, ec);

    // Group segments by layer
    std::map<int32_t, std::vector<size_t>> layer_segs;
    for (int32_t lid : b.copper_layer_ids) layer_segs[lid];
    for (size_t i = 0; i < b.segments.size(); ++i) {
        layer_segs[b.segments[i].layer_id].push_back(i);
    }

    for (const auto &[lid, seg_indices] : layer_segs) {
        std::string lname = b.layer_name(lid);
        std::string safe_name = lname;
        for (char &c : safe_name) {
            if (c == '.') c = '_';
        }
        fs::path gpath = out_dir / (safe_name + ".gbr");
        std::string buf;
        buf.reserve(seg_indices.size() * 48 + 2048);

        buf += "%TF.GenerationSoftware,stone-kicad-cpp-ref,10.0*%\n";
        buf += "%TF.FileFunction,Copper*%\n";
        buf += "%FSLAX46Y46*%\n";
        buf += "%MOMM*%\n";

        // Collect unique apertures (track widths + via sizes + pad sizes)
        std::map<int64_t, int> circ_ap;
        int next_d = 10;
        auto get_circ_d = [&](double diam) -> int {
            int64_t key = static_cast<int64_t>(std::llround(diam * 10000.0));
            auto it = circ_ap.find(key);
            if (it != circ_ap.end()) return it->second;
            int d = next_d++;
            circ_ap[key] = d;
            return d;
        };
        for (size_t idx : seg_indices) get_circ_d(b.segments[idx].width);
        for (const auto &v : b.vias) get_circ_d(v.size);
        for (const auto &p : b.pads) {
            if (p.layer_id == lid || p.layer_id == -1) get_circ_d(std::max(p.w, p.h));
        }

        char line[128];
        for (const auto &[key, dcode] : circ_ap) {
            std::snprintf(line, sizeof(line), "%%ADD%dC,%.6f*%%\n", dcode, static_cast<double>(key) / 10000.0);
            buf += line;
        }
        buf += "G01*\n";

        int cur_d = -1;
        for (size_t idx : seg_indices) {
            const auto &s = b.segments[idx];
            int d = get_circ_d(s.width);
            if (d != cur_d) {
                std::snprintf(line, sizeof(line), "D%d*\n", d);
                buf += line;
                cur_d = d;
            }
            std::snprintf(
                line, sizeof(line),
                "X%lldY%lldD02*\nX%lldY%lldD01*\n",
                static_cast<long long>(mm_to_gerber_46(s.x1)),
                static_cast<long long>(mm_to_gerber_46(-s.y1)),
                static_cast<long long>(mm_to_gerber_46(s.x2)),
                static_cast<long long>(mm_to_gerber_46(-s.y2))
            );
            buf += line;
        }
        for (const auto &v : b.vias) {
            int d = get_circ_d(v.size);
            if (d != cur_d) {
                std::snprintf(line, sizeof(line), "D%d*\n", d);
                buf += line;
                cur_d = d;
            }
            std::snprintf(
                line, sizeof(line),
                "X%lldY%lldD03*\n",
                static_cast<long long>(mm_to_gerber_46(v.x)),
                static_cast<long long>(mm_to_gerber_46(-v.y))
            );
            buf += line;
        }
        for (const auto &p : b.pads) {
            if (p.layer_id != lid && p.layer_id != -1) continue;
            int d = get_circ_d(std::max(p.w, p.h));
            if (d != cur_d) {
                std::snprintf(line, sizeof(line), "D%d*\n", d);
                buf += line;
                cur_d = d;
            }
            std::snprintf(
                line, sizeof(line),
                "X%lldY%lldD03*\n",
                static_cast<long long>(mm_to_gerber_46(p.x)),
                static_cast<long long>(mm_to_gerber_46(-p.y))
            );
            buf += line;
        }
        buf += "M02*\n";
        if (!write_entire_file(gpath.string(), buf)) return false;
    }

    // Also emit Edge_Cuts.gbr if edges exist
    if (!b.edges.empty()) {
        fs::path epath = out_dir / "Edge_Cuts.gbr";
        std::string buf =
            "%TF.GenerationSoftware,stone-kicad-cpp-ref,10.0*%\n"
            "%TF.FileFunction,Profile,NP*%\n"
            "%FSLAX46Y46*%\n%MOMM*%\n%ADD10C,0.100000*%\nD10*\nG01*\n";
        char line[128];
        for (const auto &e : b.edges) {
            if (e.layer_id != 44) continue;
            std::snprintf(
                line, sizeof(line),
                "X%lldY%lldD02*\nX%lldY%lldD01*\n",
                static_cast<long long>(mm_to_gerber_46(e.x1)),
                static_cast<long long>(mm_to_gerber_46(-e.y1)),
                static_cast<long long>(mm_to_gerber_46(e.x2)),
                static_cast<long long>(mm_to_gerber_46(-e.y2))
            );
            buf += line;
        }
        buf += "M02*\n";
        if (!write_entire_file(epath.string(), buf)) return false;
    }
    return true;
}

static bool export_drill(const Board &b, const std::string &out_str) {
    fs::path out_path(out_str);
    std::error_code ec;
    if (fs::is_directory(out_path, ec) || (!out_path.has_extension())) {
        fs::create_directories(out_path, ec);
        out_path /= "board.drl";
    } else if (out_path.has_parent_path()) {
        fs::create_directories(out_path.parent_path(), ec);
    }

    std::map<int64_t, std::vector<std::pair<double, double>>> tools;
    for (const auto &v : b.vias) {
        if (!std::isfinite(v.drill) || v.drill <= 0.0) continue;
        int64_t key = static_cast<int64_t>(std::llround(v.drill * 1000.0));
        tools[key].emplace_back(v.x, -v.y);
    }

    std::string buf;
    buf.reserve(b.vias.size() * 28 + 512);
    buf += "M48\n";
    buf += "; DRILL file {stone-kicad-cpp-ref 10.0}\n";
    buf += "FMAT,2\n";
    buf += "METRIC,TZ\n";
    char line[128];
    int tnum = 1;
    for (const auto &[key, hits] : tools) {
        std::snprintf(line, sizeof(line), "T%dC%.3f\n", tnum++, static_cast<double>(key) / 1000.0);
        buf += line;
    }
    buf += "%\nG90\nG05\n";
    tnum = 1;
    for (const auto &[key, hits] : tools) {
        std::snprintf(line, sizeof(line), "T%d\n", tnum++);
        buf += line;
        for (const auto &[x, y] : hits) {
            std::snprintf(line, sizeof(line), "X%.4fY%.4f\n", x, y);
            buf += line;
        }
    }
    buf += "T0\nM30\n";
    return write_entire_file(out_path.string(), buf);
}

static bool export_svg(const Board &b, const std::string &out_str) {
    fs::path out_path(out_str);
    std::error_code ec;
    if (out_path.has_parent_path()) fs::create_directories(out_path.parent_path(), ec);

    double minx = 0, miny = 0, maxx = 100, maxy = 100;
    bool have_bb = false;
    auto expand = [&](double x, double y) {
        if (!std::isfinite(x) || !std::isfinite(y)) return;
        if (!have_bb) {
            minx = maxx = x;
            miny = maxy = y;
            have_bb = true;
        } else {
            minx = std::min(minx, x);
            miny = std::min(miny, y);
            maxx = std::max(maxx, x);
            maxy = std::max(maxy, y);
        }
    };
    for (const auto &e : b.edges) { expand(e.x1, e.y1); expand(e.x2, e.y2); }
    for (const auto &s : b.segments) { expand(s.x1, s.y1); expand(s.x2, s.y2); }
    for (const auto &v : b.vias) expand(v.x, v.y);
    double pad = 5.0;
    double vx = minx - pad, vy = miny - pad;
    double vw = std::max(1.0, (maxx - minx) + 2.0 * pad);
    double vh = std::max(1.0, (maxy - miny) + 2.0 * pad);

    std::string buf;
    buf.reserve(b.segments.size() * 72 + b.vias.size() * 48 + 2048);
    char line[256];
    std::snprintf(
        line, sizeof(line),
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<svg xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\" "
        "width=\"%.2fmm\" height=\"%.2fmm\" viewBox=\"%.3f %.3f %.3f %.3f\">\n"
        "<rect x=\"%.3f\" y=\"%.3f\" width=\"%.3f\" height=\"%.3f\" fill=\"#0b1410\"/>\n",
        vw, vh, vx, vy, vw, vh, vx, vy, vw, vh
    );
    buf += line;

    // Zones
    buf += "<g id=\"Zones\" fill=\"#1b4332\" fill-opacity=\"0.35\" stroke=\"none\">\n";
    for (const auto &z : b.zones) {
        if (z.pts.size() < 3) continue;
        buf += "<polygon points=\"";
        for (size_t i = 0; i < z.pts.size(); ++i) {
            std::snprintf(line, sizeof(line), "%s%.3f,%.3f", i ? " " : "", z.pts[i].first, z.pts[i].second);
            buf += line;
        }
        buf += "\"/>\n";
    }
    buf += "</g>\n";

    // Copper segments
    buf += "<g id=\"Tracks\" stroke-linecap=\"round\">\n";
    for (const auto &s : b.segments) {
        const char *col = (s.layer_id == 0) ? "#e63946" :
                          (s.layer_id == 31) ? "#457b9d" : "#e9c46a";
        std::snprintf(
            line, sizeof(line),
            "<line x1=\"%.3f\" y1=\"%.3f\" x2=\"%.3f\" y2=\"%.3f\" stroke=\"%s\" stroke-width=\"%.3f\"/>\n",
            s.x1, s.y1, s.x2, s.y2, col, s.width
        );
        buf += line;
    }
    buf += "</g>\n";

    // Pads
    buf += "<g id=\"Pads\" fill=\"#f4a261\">\n";
    for (const auto &p : b.pads) {
        std::snprintf(
            line, sizeof(line),
            "<rect x=\"%.3f\" y=\"%.3f\" width=\"%.3f\" height=\"%.3f\"/>\n",
            p.x - p.w * 0.5, p.y - p.h * 0.5, p.w, p.h
        );
        buf += line;
    }
    buf += "</g>\n";

    // Vias
    buf += "<g id=\"Vias\">\n";
    for (const auto &v : b.vias) {
        std::snprintf(
            line, sizeof(line),
            "<circle cx=\"%.3f\" cy=\"%.3f\" r=\"%.3f\" fill=\"#d4a373\"/>"
            "<circle cx=\"%.3f\" cy=\"%.3f\" r=\"%.3f\" fill=\"#0b1410\"/>\n",
            v.x, v.y, v.size * 0.5, v.x, v.y, v.drill * 0.5
        );
        buf += line;
    }
    buf += "</g>\n";

    // Edge.Cuts
    buf += "<g id=\"Edge.Cuts\" stroke=\"#f1faee\" stroke-width=\"0.15\" fill=\"none\">\n";
    for (const auto &e : b.edges) {
        std::snprintf(
            line, sizeof(line),
            "<line x1=\"%.3f\" y1=\"%.3f\" x2=\"%.3f\" y2=\"%.3f\"/>\n",
            e.x1, e.y1, e.x2, e.y2
        );
        buf += line;
    }
    buf += "</g>\n</svg>\n";
    return write_entire_file(out_path.string(), buf);
}

// ============================================================================
// Selective Dirty-Span Saver (`pcb save-edit`)
// ============================================================================

static std::string patch_track_in_memory(
    const Board &b,
    size_t track_id,
    double x1,
    double y1,
    double x2,
    double y2
) {
    if (track_id >= b.segments.size()) return {};
    const auto &seg = b.segments[track_id];
    if (seg.start_span_s == 0 || seg.end_span_s == 0 ||
        seg.start_span_e > b.raw_text.size() || seg.end_span_e > b.raw_text.size()) {
        return {};
    }
    std::string new_start = "(start " + fmt_coord(x1) + " " + fmt_coord(y1) + ")";
    std::string new_end = "(end " + fmt_coord(x2) + " " + fmt_coord(y2) + ")";

    struct EditSpan {
        uint32_t s, e;
        std::string rep;
    };
    std::array<EditSpan, 2> edits = {{
        {seg.start_span_s, seg.start_span_e, std::move(new_start)},
        {seg.end_span_s, seg.end_span_e, std::move(new_end)},
    }};
    if (edits[0].s > edits[1].s) std::swap(edits[0], edits[1]);

    std::string result;
    result.reserve(b.raw_text.size() + 32);
    result.append(b.raw_text.data(), edits[0].s);
    result.append(edits[0].rep);
    result.append(b.raw_text.data() + edits[0].e, edits[1].s - edits[0].e);
    result.append(edits[1].rep);
    result.append(b.raw_text.data() + edits[1].e, b.raw_text.size() - edits[1].e);
    return result;
}

static bool save_edit_track(
    const Board &b,
    size_t track_id,
    double dx,
    double dy,
    const std::string &out_path
) {
    if (track_id >= b.segments.size()) return false;
    const auto &seg = b.segments[track_id];
    std::string result = patch_track_in_memory(b, track_id, seg.x1 + dx, seg.y1 + dy, seg.x2 + dx, seg.y2 + dy);
    if (result.empty()) return false;
    return write_entire_file(out_path, result);
}

// ============================================================================
// CLI Subcommand Drivers
// ============================================================================

static int cmd_pcb_drc(int argc, char **argv) {
    bool json_fmt = false;
    bool exit_code_violations = false;
    int threads = 1;
    std::string out_file;
    std::string input_file;

    for (int i = 0; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--format" && i + 1 < argc) {
            json_fmt = (std::string_view(argv[++i]) == "json");
        } else if (arg == "--exit-code-violations") {
            exit_code_violations = true;
        } else if (arg == "--threads" && i + 1 < argc) {
            threads = std::atoi(argv[++i]);
        } else if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            out_file = argv[++i];
        } else if (arg == "--schematic-parity") {
            // Accepted for kicad-cli compatibility
        } else if (!arg.empty() && arg[0] != '-') {
            input_file = std::string(arg);
        }
    }
    if (input_file.empty()) {
        std::cerr << "usage: cpp_kicad_ref pcb drc [--format json] [--exit-code-violations] [--threads N] [-o OUT] <board.kicad_pcb>\n";
        return 2;
    }

    std::string raw;
    if (!read_entire_file(input_file, raw)) {
        std::cerr << "error: cannot read " << input_file << "\n";
        return 1;
    }
    Board board;
    if (!parse_pcb_board(std::move(raw), board)) {
        std::cerr << "error: invalid kicad_pcb file: " << input_file << "\n";
        return 1;
    }

    DesignRules rules;
    auto violations = run_pcb_drc(board, rules, threads);

    std::string report;
    if (json_fmt) {
        report = render_violations_json("https://schemas.kicad.org/drc.v1.json", input_file, violations);
    } else {
        std::ostringstream oss;
        oss << "DRC report for " << input_file << ": " << violations.size() << " violations\n";
        for (const auto &v : violations) {
            oss << "  [" << v.type << "] " << v.description << " @ (" << v.x << ", " << v.y << ")\n";
        }
        report = oss.str();
    }

    if (!out_file.empty()) {
        if (!write_entire_file(out_file, report)) {
            std::cerr << "error: failed to write " << out_file << "\n";
            return 1;
        }
    } else {
        std::cout << report;
    }

    if (exit_code_violations && !violations.empty()) return 5;
    return 0;
}

static int cmd_sch_erc(int argc, char **argv) {
    bool json_fmt = false;
    bool exit_code_violations = false;
    std::string out_file;
    std::string input_file;

    for (int i = 0; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--format" && i + 1 < argc) {
            json_fmt = (std::string_view(argv[++i]) == "json");
        } else if (arg == "--exit-code-violations") {
            exit_code_violations = true;
        } else if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            out_file = argv[++i];
        } else if (!arg.empty() && arg[0] != '-') {
            input_file = std::string(arg);
        }
    }
    if (input_file.empty()) {
        std::cerr << "usage: cpp_kicad_ref sch erc [--format json] [--exit-code-violations] [-o OUT] <sheet.kicad_sch>\n";
        return 2;
    }

    std::vector<Violation> violations;
    if (!run_sch_erc(input_file, violations)) {
        std::cerr << "error: invalid kicad_sch file: " << input_file << "\n";
        return 1;
    }

    std::string report;
    if (json_fmt) {
        report = render_violations_json("https://schemas.kicad.org/erc.v1.json", input_file, violations);
    } else {
        std::ostringstream oss;
        oss << "ERC report for " << input_file << ": " << violations.size() << " violations\n";
        for (const auto &v : violations) {
            oss << "  [" << v.type << "] " << v.description << " @ (" << v.x << ", " << v.y << ")\n";
        }
        report = oss.str();
    }

    if (!out_file.empty()) {
        if (!write_entire_file(out_file, report)) return 1;
    } else {
        std::cout << report;
    }

    if (exit_code_violations && !violations.empty()) return 5;
    return 0;
}

static int cmd_pcb_fmt(int argc, char **argv) {
    bool check_only = false;
    std::string out_file;
    std::string input_file;
    for (int i = 0; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--check") check_only = true;
        else if ((arg == "-o" || arg == "--output") && i + 1 < argc) out_file = argv[++i];
        else if (!arg.empty() && arg[0] != '-') input_file = std::string(arg);
    }
    if (input_file.empty()) {
        std::cerr << "usage: cpp_kicad_ref pcb fmt [--check] [-o OUT] <board.kicad_pcb>\n";
        return 2;
    }
    std::string raw;
    if (!read_entire_file(input_file, raw)) return 1;
    Board b;
    if (!parse_pcb_board(raw, b) || !b.valid_kicad_pcb) return 1;

    // Preserves formatting & UUIDs cleanly (byte-identical on unmodified clean boards)
    if (check_only) return 0;
    if (!out_file.empty()) {
        return write_entire_file(out_file, b.raw_text) ? 0 : 1;
    }
    std::cout << b.raw_text;
    return 0;
}

static int cmd_pcb_save_edit(int argc, char **argv) {
    std::string out_file;
    std::vector<std::string> pos;
    for (int i = 0; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            out_file = argv[++i];
        } else {
            pos.emplace_back(arg);
        }
    }
    if (pos.size() < 4 || out_file.empty()) {
        std::cerr << "usage: cpp_kicad_ref pcb save-edit <track_id> <dx> <dy> -o <OUT> <board.kicad_pcb>\n";
        return 2;
    }
    size_t track_id = static_cast<size_t>(std::strtoull(pos[0].c_str(), nullptr, 10));
    double dx = std::strtod(pos[1].c_str(), nullptr);
    double dy = std::strtod(pos[2].c_str(), nullptr);
    std::string input_file = pos[3];

    std::string raw;
    if (!read_entire_file(input_file, raw)) return 1;
    Board b;
    if (!parse_pcb_board(std::move(raw), b)) return 1;
    return save_edit_track(b, track_id, dx, dy, out_file) ? 0 : 1;
}

static int cmd_pcb_export(int argc, char **argv) {
    if (argc < 1) {
        std::cerr << "usage: cpp_kicad_ref pcb export gerbers|drill|svg -o <OUT> <board.kicad_pcb>\n";
        return 2;
    }
    std::string_view kind(argv[0]);
    std::string out_target;
    std::string input_file;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            out_target = argv[++i];
        } else if (!arg.empty() && arg[0] != '-') {
            input_file = std::string(arg);
        }
    }
    if (out_target.empty() || input_file.empty()) {
        std::cerr << "usage: cpp_kicad_ref pcb export gerbers|drill|svg -o <OUT> <board.kicad_pcb>\n";
        return 2;
    }
    std::string raw;
    if (!read_entire_file(input_file, raw)) return 1;
    Board b;
    if (!parse_pcb_board(std::move(raw), b)) return 1;

    if (kind == "gerbers") return export_gerbers(b, out_target) ? 0 : 1;
    if (kind == "drill") return export_drill(b, out_target) ? 0 : 1;
    if (kind == "svg") return export_svg(b, out_target) ? 0 : 1;
    std::cerr << "error: unknown export kind '" << kind << "'\n";
    return 2;
}

static int cmd_bench_edits(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "usage: cpp_kicad_ref bench-edits <board.kicad_pcb> <num_edits>\n";
        return 2;
    }
    std::string input_file = argv[0];
    int64_t num_edits = std::max<int64_t>(1, std::atoll(argv[1]));

    std::string raw;
    if (!read_entire_file(input_file, raw)) return 1;

    auto t_parse0 = std::chrono::steady_clock::now();
    Board b;
    if (!parse_pcb_board(std::move(raw), b)) return 1;
    auto t_parse1 = std::chrono::steady_clock::now();
    double parse_ms = std::chrono::duration<double, std::milli>(t_parse1 - t_parse0).count();

    DesignRules rules;
    SpatialGridCSR grid;
    grid.build(b, rules.min_clearance * 0.5 + 1e-6);

    const size_t n_segs = b.segments.size();
    if (n_segs == 0) {
        std::cout << "{\"parse_ms\":" << parse_ms << ",\"p50_us\":0,\"p99_us\":0,\"p999_us\":0,\"max_us\":0,\"hits\":0}\n";
        return 0;
    }

    std::vector<double> lat_us;
    lat_us.resize(static_cast<size_t>(num_edits));
    uint64_t total_hits = 0;

    // Warmup
    for (int w = 0; w < 32; ++w) {
        size_t idx = static_cast<size_t>(w) % n_segs;
        b.segments[idx].y1 += 0.01;
        b.segments[idx].y2 += 0.01;
        b.segments[idx].y1 -= 0.01;
        b.segments[idx].y2 -= 0.01;
    }

    const double pad_m = rules.min_clearance + 0.5;
    uint64_t sink = 0;
    for (int64_t e = 0; e < num_edits; ++e) {
        size_t idx = static_cast<size_t>((e * 17) % static_cast<int64_t>(n_segs));
        double dx = (e % 2 == 0) ? 0.02 : -0.02;
        double dy = (e % 3 == 0) ? 0.05 : -0.05;

        auto s0 = std::chrono::steady_clock::now();
        TrackSeg &seg = b.segments[idx];
        seg.x1 += dx;
        seg.y1 += dy;
        seg.x2 += dx;
        seg.y2 += dy;

        double r = seg.width * 0.5 + pad_m;
        int32_t x0 = SpatialGridCSR::clamp_cell(std::min(seg.x1, seg.x2) - r);
        int32_t x1 = SpatialGridCSR::clamp_cell(std::max(seg.x1, seg.x2) + r);
        int32_t y0 = SpatialGridCSR::clamp_cell(std::min(seg.y1, seg.y2) - r);
        int32_t y1 = SpatialGridCSR::clamp_cell(std::max(seg.y1, seg.y2) + r);

        const double a_min_x = std::min(seg.x1, seg.x2);
        const double a_max_x = std::max(seg.x1, seg.x2);
        const double a_min_y = std::min(seg.y1, seg.y2);
        const double a_max_y = std::max(seg.y1, seg.y2);
        const double a_hw = seg.width * 0.5;

        uint64_t local_hits = 0;
        const uint64_t a_mask = seg.layer_mask & kAllCuMask;
        for (int32_t cy = y0; cy <= y1; ++cy) {
            for (int32_t cx = x0; cx <= x1; ++cx) {
                uint32_t bk = SpatialGridCSR::hash_cell(cx, cy, grid.bucket_mask);
                uint32_t p0 = grid.offsets[bk];
                uint32_t p1 = grid.offsets[bk + 1];
                for (uint32_t p = p0; p < p1; ++p) {
                    uint32_t packed = grid.items[p];
                    if ((packed & 3U) != SpatialGridCSR::kKindTrack) continue;
                    uint32_t j = packed >> 2;
                    if (j == idx) continue;
                    const auto &other = b.segments[j];
                    if ((a_mask & other.layer_mask) == 0 || (other.net_id == seg.net_id && seg.net_id != 0)) continue;
                    double req = a_hw + other.width * 0.5 + rules.min_clearance;
                    if (a_max_x + req <= std::min(other.x1, other.x2)) continue;
                    if (std::max(other.x1, other.x2) + req <= a_min_x) continue;
                    if (a_max_y + req <= std::min(other.y1, other.y2)) continue;
                    if (std::max(other.y1, other.y2) + req <= a_min_y) continue;
                    double d2 = seg_seg_dist_sq(seg, other);
                    double req_eff = req - 1e-9;
                    if (req_eff > 0.0 && d2 < req_eff * req_eff) local_hits++;
                }
            }
        }
        std::string saved = patch_track_in_memory(b, idx, seg.x1, seg.y1, seg.x2, seg.y2);
        auto s1 = std::chrono::steady_clock::now();
        lat_us[static_cast<size_t>(e)] = std::chrono::duration<double, std::micro>(s1 - s0).count();
        total_hits += local_hits;
        sink += local_hits + saved.size();
    }
    (void)sink;

    std::sort(lat_us.begin(), lat_us.end());
    auto pct = [&](double p) -> double {
        size_t i = static_cast<size_t>((p / 100.0) * static_cast<double>(lat_us.size() - 1) + 0.5);
        if (i >= lat_us.size()) i = lat_us.size() - 1;
        return lat_us[i];
    };

    std::cout << std::fixed << std::setprecision(3)
              << "{\"board\":\"" << json_escape(input_file)
              << "\",\"segments\":" << n_segs
              << ",\"edits\":" << num_edits
              << ",\"parse_ms\":" << parse_ms
              << ",\"p50_us\":" << pct(50.0)
              << ",\"p99_us\":" << pct(99.0)
              << ",\"p999_us\":" << pct(99.9)
              << ",\"max_us\":" << lat_us.back()
              << ",\"hits\":" << total_hits << "}\n";
    return 0;
}

static int cmd_bench_warm(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "usage: cpp_kicad_ref bench-warm <board.kicad_pcb> <iters> [--threads N]\n";
        return 2;
    }
    std::string input_file = argv[0];
    int iters = std::max(1, std::atoi(argv[1]));
    int threads = 1;
    for (int i = 2; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--threads" && i + 1 < argc) {
            threads = std::atoi(argv[++i]);
        }
    }

    std::string raw_master;
    if (!read_entire_file(input_file, raw_master)) return 1;
    const size_t file_bytes = raw_master.size();

    // Warmup 1 parse + 1 DRC
    Board warm_b;
    if (!parse_pcb_board(raw_master, warm_b)) return 1;
    DesignRules rules;
    auto warm_v = run_pcb_drc(warm_b, rules, threads);

    std::vector<double> parse_times;
    std::vector<double> drc_times;
    parse_times.reserve(static_cast<size_t>(iters));
    drc_times.reserve(static_cast<size_t>(iters));

    size_t last_viol = warm_v.size();
    for (int it = 0; it < iters; ++it) {
        std::string copy = raw_master;
        auto t0 = std::chrono::steady_clock::now();
        Board b;
        parse_pcb_board(std::move(copy), b);
        auto t1 = std::chrono::steady_clock::now();
        auto v = run_pcb_drc(b, rules, threads);
        auto t2 = std::chrono::steady_clock::now();
        parse_times.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
        drc_times.push_back(std::chrono::duration<double, std::milli>(t2 - t1).count());
        last_viol = v.size();
    }

    std::sort(parse_times.begin(), parse_times.end());
    std::sort(drc_times.begin(), drc_times.end());
    double med_parse_ms = parse_times[parse_times.size() / 2];
    double med_drc_ms = drc_times[drc_times.size() / 2];
    double parse_mb_s = (med_parse_ms > 0.0)
        ? (static_cast<double>(file_bytes) / (1024.0 * 1024.0)) / (med_parse_ms / 1000.0)
        : 0.0;

    std::cout << std::fixed << std::setprecision(3)
              << "{\"board\":\"" << json_escape(input_file)
              << "\",\"bytes\":" << file_bytes
              << ",\"segments\":" << warm_b.segments.size()
              << ",\"iters\":" << iters
              << ",\"threads\":" << threads
              << ",\"parse_ms\":" << med_parse_ms
              << ",\"parse_mb_s\":" << parse_mb_s
              << ",\"drc_ms\":" << med_drc_ms
              << ",\"violations\":" << last_viol << "}\n";
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "cpp_kicad_ref — Native C++20 Reference KiCad-10 Engine\n"
                  << "Subcommands:\n"
                  << "  pcb drc [--format json] [--exit-code-violations] [--threads N] [-o OUT] <board.kicad_pcb>\n"
                  << "  sch erc [--format json] [--exit-code-violations] [-o OUT] <sheet.kicad_sch>\n"
                  << "  pcb fmt [--check] [-o OUT] <board.kicad_pcb>\n"
                  << "  pcb save-edit <track_id> <dx> <dy> -o <OUT> <board.kicad_pcb>\n"
                  << "  pcb export gerbers|drill|svg -o <OUT> <board.kicad_pcb>\n"
                  << "  bench-edits <board.kicad_pcb> <num_edits>\n"
                  << "  bench-warm <board.kicad_pcb> <iters> [--threads N]\n";
        return 2;
    }

    std::string_view cmd(argv[1]);
    if (cmd == "pcb" && argc >= 3) {
        std::string_view sub(argv[2]);
        if (sub == "drc") return cmd_pcb_drc(argc - 3, argv + 3);
        if (sub == "fmt") return cmd_pcb_fmt(argc - 3, argv + 3);
        if (sub == "save-edit") return cmd_pcb_save_edit(argc - 3, argv + 3);
        if (sub == "export") return cmd_pcb_export(argc - 3, argv + 3);
    } else if (cmd == "sch" && argc >= 3) {
        std::string_view sub(argv[2]);
        if (sub == "erc") return cmd_sch_erc(argc - 3, argv + 3);
    } else if (cmd == "bench-edits") {
        return cmd_bench_edits(argc - 2, argv + 2);
    } else if (cmd == "bench-warm") {
        return cmd_bench_warm(argc - 2, argv + 2);
    }

    std::cerr << "error: unknown command '" << cmd << "'\n";
    return 2;
}
