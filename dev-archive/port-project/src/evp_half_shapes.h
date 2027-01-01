// LIFTED WHOLE from enhanced-vr-presence gamehalf/evp_half_shapes.h (head 1029450, 2027-01-01): never edited here; a change is made there and copied again.
// evp_half_shapes.h -- a zone's shape, for every zone in every game (2027-01-01; RE8-370, RE8-369).
//
// Tefa, 2027-01-01: "shape it how i want to, make a 3d star if i wanted to shape it with nodes that can be added or
// removed. same shaping tech would be great for all zones we use in all games".
//
// A shape is NODES (a point and a thickness) joined by LINKS. Everything the app has today is a small case of it:
//   one node                    = the plain sphere
//   two nodes, one link         = the stretched zone (the "sausage"), thicker at one end if wanted
//   a middle node linked to five tips = a 3D star
// A point is inside when it is inside any node's ball or any link's tube. That is one distance per node and per link:
// a dozen multiplications each, so twenty zones of eight nodes cost nothing in a frame.
//
// The grip animation zone (RE8-369) needs one more number: HOW FAR IN the hand is, 0 at the outer edge and 1 at the
// middle, whatever the shape. Depth() gives it: along the straight line from the middle through the hand, how much of the
// way from the edge the hand has come. The hand's way onto the part is then an animation played by that number.
//
// Plain C++17, nothing else. Tested by evp_half_test.cpp.
#pragma once
// (no variable here is named near, far, in, out or small: a Windows plugin has those as macros)

#include <cmath>
#include <vector>

namespace evph
{
	const int kNodesMax = 32;		// a shape's nodes at most (the app's own limit should be the same)

	struct Vec3 { double x = 0, y = 0, z = 0; };
	inline Vec3 operator+(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
	inline Vec3 operator-(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
	inline Vec3 operator*(const Vec3& a, double s) { return { a.x * s, a.y * s, a.z * s }; }
	inline double Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	inline double Length(const Vec3& a) { return std::sqrt(Dot(a, a)); }

	struct ShapeNode { Vec3 at; double r = 0.03; };		// about the zone's middle, metres
	struct ShapeLink { int a = 0, b = 0; };

	struct Shape
	{
		std::vector<ShapeNode> nodes;
		std::vector<ShapeLink> links;

		// Below 0 = inside, 0 = on the surface, above = that far outside (metres; a close estimate on a link that changes
		// thickness, exact everywhere else). The point is given about the zone's middle.
		double Distance(const Vec3& p) const
		{
			double best = 1e9;
			for (const auto& n : nodes) best = std::fmin(best, Length(p - n.at) - n.r);
			for (const auto& l : links)
			{
				const ShapeNode& a = nodes[l.a];
				const ShapeNode& b = nodes[l.b];
				const Vec3 ab = b.at - a.at;
				const double len2 = Dot(ab, ab);
				double t = len2 > 1e-12 ? Dot(p - a.at, ab) / len2 : 0;
				t = t < 0 ? 0 : t > 1 ? 1 : t;
				best = std::fmin(best, Length(p - (a.at + ab * t)) - (a.r + (b.r - a.r) * t));
			}
			return best;
		}
		bool Holds(const Vec3& p) const { return !nodes.empty() && Distance(p) <= 0; }

		// How far the shape reaches from `middle` along a direction (unit length): its OUTER edge there. Looked for from far
		// out inward, so a hollow or a gap between two arms never counts as the edge. 0 = the shape is not met on that line.
		double Edge(const Vec3& dir, const Vec3& middle = Vec3()) const
		{
			if (nodes.empty()) return 0;
			const double farOut = Length(middle) + Reach() + 0.001;
			double outer = farOut, inner = -1;
			const int kMarch = 48;
			for (int i = 1; i <= kMarch; ++i)			// from far out toward the middle: the first inside sample
			{
				const double s = farOut - farOut * i / kMarch;
				if (Distance(middle + dir * s) <= 0) { inner = s; break; }
				outer = s;
			}
			if (inner < 0) return 0;
			for (int i = 0; i < 16; ++i)				// then halve onto the edge
			{
				const double mid = (inner + outer) / 2;
				if (Distance(middle + dir * mid) <= 0) inner = mid; else outer = mid;
			}
			return inner;
		}

		// How far in: 0 at the outer edge (and outside), 1 at `middle`: along the line from the middle through the point,
		// how much of the way from the edge the point has come.
		double Depth(const Vec3& p, const Vec3& middle = Vec3()) const
		{
			if (nodes.empty() || Distance(p) > 0) return 0;
			const Vec3 d = p - middle;
			const double dist = Length(d);
			if (dist < 1e-6) return 1;
			const double edge = Edge(d * (1 / dist), middle);
			if (edge <= dist) return 0;
			const double depth = 1 - dist / edge;
			return depth < 0 ? 0 : depth > 1 ? 1 : depth;
		}

		// the farthest the shape reaches from its own origin
		double Reach() const
		{
			double r = 0;
			for (const auto& n : nodes) r = std::fmax(r, Length(n.at) + n.r);
			return r;
		}
	};

	inline Shape Ball(double r) { Shape s; s.nodes.push_back({ Vec3(), r }); return s; }
	inline Shape Sausage(const Vec3& a, const Vec3& b, double r) { Shape s; s.nodes.push_back({ a, r }); s.nodes.push_back({ b, r }); s.links.push_back({ 0, 1 }); return s; }
}
