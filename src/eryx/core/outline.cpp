#include "outline.h"

#include <math.h>
#include <string.h>

#include <algorithm>

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "../../third_party/stb_truetype/stb_truetype.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

/* A point of an outline. */
struct OPoint {
	double x, y;
};

typedef std::vector<OPoint> Ring;

/* OURS */
static unsigned be16(const u8 *p)
{
	return (unsigned)p[0] << 8 | p[1];
}

/* OURS. winAscent + winDescent from the OS/2 table: the cell height GDI scales a font by; 0 if absent. */
static unsigned cell_height(const std::vector<u8> &f)
{
	size_t n, i;

	if (f.size() < 12) {
		return 0;
	}
	n = be16(&f[4]);
	for (i = 0; i < n && 12 + 16 * i + 16 <= f.size(); i++) {
		const u8 *r = &f[12 + 16 * i];
		size_t    off = (size_t)r[8] << 24 | (size_t)r[9] << 16 | (size_t)r[10] << 8 | r[11];

		if (memcmp(r, "OS/2", 4) == 0 && off + 78 <= f.size()) {
			return be16(&f[off + 74]) + be16(&f[off + 76]);
		}
	}
	return 0;
}

/* OURS. (a - o) x (b - o): positive when o, a, b turn counter-clockwise. */
static double cross(const OPoint &o, const OPoint &a, const OPoint &b)
{
	return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

/* OURS. Twice the signed area: positive counter-clockwise. */
static double area2(const Ring &r)
{
	double a = 0.0;
	size_t i;

	for (i = 0; i < r.size(); i++) {
		const OPoint &p = r[i], &q = r[(i + 1) % r.size()];

		a += p.x * q.y - q.x * p.y;
	}
	return a;
}

/* OURS. Whether p lies inside ring r, by crossings. */
static bool inside(const Ring &r, const OPoint &p)
{
	bool   in = false;
	size_t i, j;

	for (i = 0, j = r.size() - 1; i < r.size(); j = i++) {
		if ((r[i].y > p.y) != (r[j].y > p.y)
		    && p.x < (r[j].x - r[i].x) * (p.y - r[i].y) / (r[j].y - r[i].y) + r[i].x) {
			in = !in;
		}
	}
	return in;
}

/* OURS. p in triangle a, b, c (counter-clockwise), its edges included. */
static bool in_triangle(const OPoint &a, const OPoint &b, const OPoint &c, const OPoint &p)
{
	return cross(a, b, p) >= 0.0 && cross(b, c, p) >= 0.0 && cross(c, a, p) >= 0.0;
}

/* OURS */
static bool same(const OPoint &a, const OPoint &b)
{
	return a.x == b.x && a.y == b.y;
}

/*
 * OURS. Joins a clockwise hole into a counter-clockwise ring: from the
 * hole's rightmost vertex M a ray along +x meets the ring at I on an
 * edge whose right end is P; a reflex vertex of the ring inside M, I, P
 * at the smallest angle to the ray takes P's place; the ring then runs
 * to P, round the hole from M back to M, and on from P.
 */
static void bridge(Ring &ring, const Ring &hole)
{
	size_t n = ring.size(), mi = 0, pi = n, i;
	double best = 1e300, angle = 1e300;
	OPoint m, ip;
	Ring   out;

	for (i = 1; i < hole.size(); i++) {
		if (hole[i].x > hole[mi].x) {
			mi = i;
		}
	}
	m = hole[mi];
	for (i = 0; i < n; i++) {
		const OPoint &a = ring[i], &b = ring[(i + 1) % n];
		double        x;

		if (a.y == b.y || (a.y > m.y) == (b.y > m.y)) {
			continue;
		}
		x = a.x + (m.y - a.y) * (b.x - a.x) / (b.y - a.y);
		if (x >= m.x && x < best) {
			best = x;
			pi = a.x > b.x ? i : (i + 1) % n;
		}
	}
	if (pi == n) {
		ring.insert(ring.end(), hole.begin(), hole.end());
		return;
	}
	ip.x = best;
	ip.y = m.y;
	{
		OPoint p = ring[pi], a = m, b = ip, c = p;
		size_t q = pi;

		if (cross(a, b, c) < 0.0) {
			std::swap(b, c);
		}
		for (i = 0; i < n; i++) {
			const OPoint &v = ring[i];
			double        t;

			if (i == q || same(v, p) || cross(ring[(i + n - 1) % n], v, ring[(i + 1) % n]) >= 0.0
			    || !in_triangle(a, b, c, v)) {
				continue;
			}
			t = atan2(fabs(v.y - m.y), v.x - m.x);
			if (t < angle) {
				angle = t;
				pi = i;
			}
		}
	}
	for (i = 0; i <= pi; i++) {
		out.push_back(ring[i]);
	}
	for (i = 0; i <= hole.size(); i++) {
		out.push_back(hole[(mi + i) % hole.size()]);
	}
	out.push_back(ring[pi]);
	for (i = pi + 1; i < n; i++) {
		out.push_back(ring[i]);
	}
	ring.swap(out);
}

/*
 * OURS. Ear clipping of a counter-clockwise ring, triangles appended to
 * faces as x, y pairs. A vertex is an ear when it turns left and no
 * other vertex - bar those at its own corners' places, which bridges
 * repeat - lies in its triangle; when none is, the flattest vertex goes.
 */
static void earclip(const Ring &ring, std::vector<double> &faces)
{
	std::vector<size_t> idx;
	size_t              i, k, q;

	for (i = 0; i < ring.size(); i++) {
		idx.push_back(i);
	}
	while (idx.size() > 3) {
		size_t m = idx.size(), cut = m, flattest = 0;
		double flat = 1e300;

		for (k = 0; k < m && cut == m; k++) {
			const OPoint &a = ring[idx[(k + m - 1) % m]], &b = ring[idx[k]], &c = ring[idx[(k + 1) % m]];
			double        t = cross(a, b, c);
			bool          ear = t > 0.0;

			if (fabs(t) < flat) {
				flat = fabs(t);
				flattest = k;
			}
			for (q = 0; q < m && ear; q++) {
				const OPoint &p = ring[idx[q]];

				if (q != k && q != (k + m - 1) % m && q != (k + 1) % m && !same(p, a) && !same(p, b)
				    && !same(p, c) && in_triangle(a, b, c, p)) {
					ear = false;
				}
			}
			if (ear) {
				cut = k;
			}
		}
		if (cut == m) {
			cut = flattest;
		}
		{
			const OPoint &a = ring[idx[(cut + m - 1) % m]], &b = ring[idx[cut]], &c = ring[idx[(cut + 1) % m]];

			if (cross(a, b, c) > 0.0) {
				double t[6] = { a.x, a.y, b.x, b.y, c.x, c.y };

				faces.insert(faces.end(), t, t + 6);
			}
		}
		idx.erase(idx.begin() + (long)cut);
	}
	if (idx.size() == 3 && cross(ring[idx[0]], ring[idx[1]], ring[idx[2]]) > 0.0) {
		double t[6] = { ring[idx[0]].x, ring[idx[0]].y, ring[idx[1]].x,
		                ring[idx[1]].y, ring[idx[2]].x, ring[idx[2]].y };

		faces.insert(faces.end(), t, t + 6);
	}
}

/* OURS. The rightmost x of a ring, to bridge holes from the right first. */
static bool right_first(const Ring *a, const Ring *b)
{
	double xa = -1e300, xb = -1e300;
	size_t i;

	for (i = 0; i < a->size(); i++) {
		xa = std::max(xa, (*a)[i].x);
	}
	for (i = 0; i < b->size(); i++) {
		xb = std::max(xb, (*b)[i].x);
	}
	return xa > xb;
}

/*
 * OURS. Codepoint c's glyph: its contours, each curve as steps lines,
 * scaled by the cell height onto the 2048 grid; a contour inside an odd
 * number of others is a hole. Each outer contour, counter-clockwise,
 * takes its holes, clockwise, and is ear-clipped.
 */
bool Outline_Glyph_Make(const std::vector<u8> &font, int c, int steps, Outline_Glyph &out)
{
	stbtt_fontinfo    info;
	stbtt_vertex     *v = NULL;
	unsigned          cell = cell_height(font);
	double            k, cx = 0.0, cy = 0.0;
	int               n, i, s, adv, lsb;
	std::vector<Ring> rings;
	size_t            r, h;

	out = Outline_Glyph();
	if (font.empty() || cell == 0 || !stbtt_InitFont(&info, &font[0], 0)) {
		return false;
	}
	k = 2048.0 / cell;
	stbtt_GetCodepointHMetrics(&info, c, &adv, &lsb);
	out.advance = floor(adv * k + 0.5) / 2048.0;
	n = stbtt_GetCodepointShape(&info, c, &v);
	for (i = 0; i < n; i++) {
		double x = v[i].x, y = v[i].y;

		if (v[i].type == STBTT_vmove) {
			rings.push_back(Ring());
		} else if (!rings.empty()) {
			for (s = 1; s <= steps; s++) {
				double t = (double)s / steps, u = 1.0 - t;
				OPoint p;

				if (v[i].type == STBTT_vline) {
					s = steps;
					t = 1.0;
					u = 0.0;
				}
				if (v[i].type == STBTT_vcubic) {
					p.x = u * u * u * cx + 3 * u * u * t * v[i].cx + 3 * u * t * t * v[i].cx1 + t * t * t * x;
					p.y = u * u * u * cy + 3 * u * u * t * v[i].cy + 3 * u * t * t * v[i].cy1 + t * t * t * y;
				} else {
					p.x = u * u * cx + 2 * u * t * v[i].cx + t * t * x;
					p.y = u * u * cy + 2 * u * t * v[i].cy + t * t * y;
				}
				p.x = floor(p.x * k + 0.5) / 2048.0;
				p.y = floor(p.y * k + 0.5) / 2048.0;
				if (rings.back().empty() || !same(rings.back().back(), p)) {
					rings.back().push_back(p);
				}
			}
		}
		cx = x;
		cy = y;
	}
	stbtt_FreeShape(&info, v);
	for (r = 0; r < rings.size(); r++) {
		Ring &g = rings[r];

		while (g.size() > 1 && same(g.front(), g.back())) {
			g.pop_back();
		}
		if (g.size() < 3) {
			rings.erase(rings.begin() + (long)r--);
		}
	}
	out.x0 = out.y0 = 1e300;
	out.x1 = out.y1 = -1e300;
	{
		std::vector<bool>         hole(rings.size(), false);
		std::vector<const Ring *> holes;

		for (r = 0; r < rings.size(); r++) {
			int depth = 0;

			for (h = 0; h < rings.size(); h++) {
				if (h != r && inside(rings[h], rings[r][0])) {
					depth++;
				}
			}
			hole[r] = (depth & 1) != 0;
			if ((area2(rings[r]) > 0.0) == hole[r]) {
				std::reverse(rings[r].begin(), rings[r].end());
			}
			for (h = 0; h < rings[r].size(); h++) {
				out.x0 = std::min(out.x0, rings[r][h].x);
				out.y0 = std::min(out.y0, rings[r][h].y);
				out.x1 = std::max(out.x1, rings[r][h].x);
				out.y1 = std::max(out.y1, rings[r][h].y);
			}
			std::vector<double> flat;

			for (h = 0; h < rings[r].size(); h++) {
				flat.push_back(rings[r][h].x);
				flat.push_back(rings[r][h].y);
			}
			out.contours.push_back(flat);
		}
		for (r = 0; r < rings.size(); r++) {
			Ring poly = rings[r];

			if (hole[r]) {
				continue;
			}
			holes.clear();
			for (h = 0; h < rings.size(); h++) {
				if (hole[h] && inside(rings[r], rings[h][0])) {
					bool nearer = true;
					size_t o;

					for (o = 0; o < rings.size(); o++) {
						if (o != r && !hole[o] && inside(rings[r], rings[o][0])
						    && inside(rings[o], rings[h][0])) {
							nearer = false;
						}
					}
					if (nearer) {
						holes.push_back(&rings[h]);
					}
				}
			}
			std::sort(holes.begin(), holes.end(), right_first);
			for (h = 0; h < holes.size(); h++) {
				bridge(poly, *holes[h]);
			}
			earclip(poly, out.faces);
		}
	}
	if (rings.empty()) {
		out.x0 = out.y0 = out.x1 = out.y1 = 0.0;
	}
	return true;
}
