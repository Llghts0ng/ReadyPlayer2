// Step 5e-4, Minecraft movement: Skyrim's collision around Steve goes to Minecraft as exact triangles, so Minecraft's
// own movement code (walking, sprinting, jumping, stepping up, falling) runs against Skyrim's ground and walls
// (master design principle 5: the world sets the terrain and collision, the avatar keeps its home game's movement).
//
// Adapted from SkyCraft's skse/src/Collision.cpp (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later:
//  - only the triangles are sent (what the player collides with). SkyCraft's 1/8-block voxels, for dropped items, mobs
//    and digging, are left out until those arrive (step 5e-5 and later);
//  - digging (materials, dug-out holes) is left out (master design principle 12: mining Skyrim is a later item).
//
// Main thread: picks which 8x8x8-block regions to (re)send, walks Havok's world under its read lock and copies out every
// triangle and convex primitive touching the region. Worker thread: turns primitives into triangles and writes them to
// the collision ring of the avatar link.

#include "SkyrimCollision.h"

#include <unordered_set>

#include "AvatarLink.h"

namespace SkyrimCollision
{
	namespace
	{
		using namespace std::chrono_literals;
		using Clock = std::chrono::steady_clock;

		constexpr int  kRadius = 5;  // regions around Steve horizontally
		constexpr int  kBelow = 3;   // regions below him
		constexpr int  kAbove = 2;   // regions above him
		constexpr auto kRefreshNear = 1000ms;  // regions next to him are sent again this often (doors open and close)
		constexpr auto kFrameBudget = 2500us;
		constexpr int  kMaxHarvestsPerFrame = 3;
		constexpr int  kMaxKeys = 16384;

		// Mirrored in Minecraft's SkyrimCollision.java (SkyCraft's ColTri and ColRegion).
		enum : std::uint32_t { kTriStairHelper = 1 };  // Skyrim's invisible stair ramps: walkable, never a wall
		struct ColTri
		{
			float         v[9];  // three corners, Minecraft space
			std::uint32_t flags;
		};
		static_assert(sizeof(ColTri) == 40);
		struct ColRegion
		{
			std::int32_t  minX, minY, minZ, maxX, maxY, maxZ;  // inclusive block box this message replaces
			std::uint32_t epoch, count;
		};
		static_assert(sizeof(ColRegion) == 32);

		struct Tri
		{
			float v[9];  // Minecraft space
		};
		struct Obb
		{
			float c[3];
			float axis[3][3];  // unit axes, Minecraft space
			float half[3];     // half extents including Havok's convex radius, blocks
		};
		struct Capsule
		{
			float a[3], b[3];
			float r;
		};
		struct Convex
		{
			std::vector<std::array<float, 4>> planes;  // n.p + d <= 0 inside, Minecraft space
			float                             lo[3], hi[3];
		};
		struct Job
		{
			int                  rx = 0, ry = 0, rz = 0;
			std::uint32_t        epoch = 0;
			bool                 clear = false;
			std::vector<Tri>     tris;
			std::vector<Obb>     boxes;
			std::vector<Capsule> capsules;
			std::vector<Convex>  convexes;
			std::vector<Tri>     helperTris;  // stair ramps: sent as triangles flagged kTriStairHelper
		};
		struct Body
		{
			const RE::hkpShape* shape;
			const float*        xf;            // hkTransform (column-major rotation + translation)
			float               lo[3], hi[3];  // world bounding box, Minecraft space
			bool                helper;        // stair helper
		};

		// Blocks per Havok unit (Havok unit = 69.99125 game units, block = 70 game units).
		float BlocksPerHavok() { return RE::bhkWorld::GetWorldScaleInverse() / static_cast<float>(McSpace::kUnitsPerBlock); }

		bool Finite(const float* a_v, int a_n)
		{
			for (int i = 0; i < a_n; ++i) {
				if (!std::isfinite(a_v[i]) || std::fabs(a_v[i]) > 1.0e6f) return false;
			}
			return true;
		}

		// Havok transform: rotation columns at [0..2], [4..6], [8..10]; translation at [12..14].
		void XfPoint(const float* a_xf, const float* a_p, float* a_out)
		{
			for (int i = 0; i < 3; ++i) a_out[i] = a_xf[i] * a_p[0] + a_xf[4 + i] * a_p[1] + a_xf[8 + i] * a_p[2] + a_xf[12 + i];
		}

		void XfDir(const float* a_xf, const float* a_d, float* a_out)
		{
			for (int i = 0; i < 3; ++i) a_out[i] = a_xf[i] * a_d[0] + a_xf[4 + i] * a_d[1] + a_xf[8 + i] * a_d[2];
		}

		void XfCompose(const float* a_parent, const float* a_child, float* a_out)
		{
			for (int c = 0; c < 3; ++c) {
				XfDir(a_parent, a_child + c * 4, a_out + c * 4);
				a_out[c * 4 + 3] = 0.0f;
			}
			XfPoint(a_parent, a_child + 12, a_out + 12);
			a_out[15] = 1.0f;
		}

		bool XfLooksValid(const float* a_xf)
		{
			if (!Finite(a_xf, 16)) return false;
			for (int c = 0; c < 3; ++c) {
				const float* col = a_xf + c * 4;
				if (std::fabs(col[0] * col[0] + col[1] * col[1] + col[2] * col[2] - 1.0f) > 0.05f) return false;
			}
			return true;
		}

		// Havok world space -> Minecraft space.
		void HkToMc(const float* a_h, float a_k, float* a_out)
		{
			a_out[0] = a_h[0] * a_k;
			a_out[1] = a_h[2] * a_k;
			a_out[2] = -a_h[1] * a_k;
		}

		void HkDirToMc(const float* a_h, float* a_out)
		{
			a_out[0] = a_h[0];
			a_out[1] = a_h[2];
			a_out[2] = -a_h[1];
		}

		void HkAabbToMc(const RE::hkAabb& a_box, float a_k, float* a_lo, float* a_hi)
		{
			alignas(16) float mn[4], mx[4];
			_mm_store_ps(mn, a_box.min.quad);
			_mm_store_ps(mx, a_box.max.quad);
			a_lo[0] = mn[0] * a_k;
			a_hi[0] = mx[0] * a_k;
			a_lo[1] = mn[2] * a_k;
			a_hi[1] = mx[2] * a_k;
			a_lo[2] = -mx[1] * a_k;
			a_hi[2] = -mn[1] * a_k;
		}

		bool Overlaps(const float* a_lo, const float* a_hi, const float* b_lo, const float* b_hi)
		{
			return a_lo[0] <= b_hi[0] && a_hi[0] >= b_lo[0] && a_lo[1] <= b_hi[1] && a_hi[1] >= b_lo[1] && a_lo[2] <= b_hi[2] && a_hi[2] >= b_lo[2];
		}

		const float* Vec(const void* a_base, std::size_t a_offset)
		{
			return reinterpret_cast<const float*>(reinterpret_cast<const std::uint8_t*>(a_base) + a_offset);
		}

		template <class T>
		T Field(const void* a_base, std::size_t a_offset)
		{
			T value;
			std::memcpy(&value, reinterpret_cast<const std::uint8_t*>(a_base) + a_offset, sizeof(T));
			return value;
		}

		bool Included(RE::COL_LAYER a_layer)
		{
			switch (a_layer) {
			case RE::COL_LAYER::kStairHelper:
			case RE::COL_LAYER::kStatic:
			case RE::COL_LAYER::kAnimStatic:
			case RE::COL_LAYER::kTransparent:
			case RE::COL_LAYER::kTrees:
			case RE::COL_LAYER::kProps:
			case RE::COL_LAYER::kTerrain:
			case RE::COL_LAYER::kGround:
			case RE::COL_LAYER::kInvisibleWall:
				return true;
			default:
				return false;
			}
		}

		inline void Sub(const float* a, const float* b, float* o) { o[0] = a[0] - b[0], o[1] = a[1] - b[1], o[2] = a[2] - b[2]; }
		inline void Cross(const float* a, const float* b, float* o)
		{
			o[0] = a[1] * b[2] - a[2] * b[1];
			o[1] = a[2] * b[0] - a[0] * b[2];
			o[2] = a[0] * b[1] - a[1] * b[0];
		}
		inline float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

		// Havok's shape layouts are partly reverse-engineered (SkyCraft); a bad read must never take the game down.
		bool GuardedAabb(const RE::hkpShape* a_shape, const float* a_xf, RE::hkAabb& a_out)
		{
			__try {
				a_shape->GetAabbImpl(*reinterpret_cast<const RE::hkTransform*>(a_xf), 0.0f, a_out);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		using CollectFn = void (*)(const RE::hkpShape*, const float*, const float*, const float*, void*);
		bool GuardedCall(CollectFn a_fn, const RE::hkpShape* a_shape, const float* a_xf, const float* a_lo, const float* a_hi, void* a_job)
		{
			__try {
				a_fn(a_shape, a_xf, a_lo, a_hi, a_job);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		std::uint64_t RegionKey(int a_x, int a_y, int a_z)
		{
			return (std::uint64_t(std::uint32_t(a_x) & 0x1FFFFF) << 42) | (std::uint64_t(std::uint32_t(a_y) & 0x1FFFFF) << 21) | (std::uint32_t(a_z) & 0x1FFFFF);
		}

		// --- state ------------------------------------------------------------------------------------------------
		std::mutex                                                   gMutex;
		std::condition_variable                                      gWake;
		std::deque<Job>                                              gQueue;
		std::atomic<std::uint32_t>                                   gEpoch{ 0 };
		std::unordered_map<std::uint64_t, Clock::time_point>         gHarvested;  // main thread only
		std::vector<Body>                                            gBodies;     // main thread only
		std::vector<std::array<int, 3>>                              gOffsets;    // nearest first
		std::mutex                                                   gLoggedLock;
		std::unordered_set<int>                                      gLoggedTypes;
		std::atomic<std::uint64_t>                                   gTrianglesSent{ 0 }, gRegionsSent{ 0 }, gDropped{ 0 };

		void TriangulateInto(const Job& a_src, std::vector<Tri>& a_out);

		void LogOnce(int a_key, const std::function<void()>& a_log)
		{
			std::scoped_lock lock(gLoggedLock);
			if (gLoggedTypes.insert(a_key).second) a_log();
		}

		void EmitAabbFallback(const RE::hkpShape* a_shape, const float* a_xf, Job& a_job)
		{
			RE::hkAabb box;
			a_shape->GetAabbImpl(*reinterpret_cast<const RE::hkTransform*>(a_xf), 0.0f, box);
			float lo[3], hi[3];
			HkAabbToMc(box, BlocksPerHavok(), lo, hi);
			if (!Finite(lo, 3) || !Finite(hi, 3) || hi[0] - lo[0] > 64 || hi[1] - lo[1] > 64 || hi[2] - lo[2] > 64) return;
			Obb obb{};
			for (int i = 0; i < 3; ++i) {
				obb.c[i] = (lo[i] + hi[i]) * 0.5f;
				obb.half[i] = (hi[i] - lo[i]) * 0.5f;
				obb.axis[i][i] = 1.0f;
			}
			a_job.boxes.push_back(obb);
		}

		void Collect(const RE::hkpShape* a_shape, const float* a_xf, const float a_lo[3], const float a_hi[3], Job& a_job, int a_depth)
		{
			if (!a_shape || a_depth > 8 || a_job.tris.size() > 400000) return;
			const float k = BlocksPerHavok();
			using T = RE::hkpShapeType;
			const auto type = a_shape->type;

			switch (type) {
			case T::kMOPP:
			case T::kBVTree:
				{
					auto* bv = static_cast<const RE::hkpBvTreeShape*>(a_shape);
					// Query box -> Havok world -> shape-local (inverse transform of the 8 corners).
					float hlo[3] = { a_lo[0] / k, -a_hi[2] / k, a_lo[1] / k };
					float hhi[3] = { a_hi[0] / k, -a_lo[2] / k, a_hi[1] / k };
					float llo[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, lhi[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
					for (int c = 0; c < 8; ++c) {
						const float p[3] = { (c & 1) ? hhi[0] : hlo[0], (c & 2) ? hhi[1] : hlo[1], (c & 4) ? hhi[2] : hlo[2] };
						const float d[3] = { p[0] - a_xf[12], p[1] - a_xf[13], p[2] - a_xf[14] };
						for (int i = 0; i < 3; ++i) {
							const float v = a_xf[i * 4] * d[0] + a_xf[i * 4 + 1] * d[1] + a_xf[i * 4 + 2] * d[2];  // R^T d
							llo[i] = std::min(llo[i], v);
							lhi[i] = std::max(lhi[i], v);
						}
					}
					RE::hkAabb local;
					local.min = RE::hkVector4(llo[0], llo[1], llo[2], 0.0f);
					local.max = RE::hkVector4(lhi[0], lhi[1], lhi[2], 0.0f);
					static thread_local std::vector<RE::hkpShapeKey> keys(kMaxKeys);
					const auto found = std::min<std::uint32_t>(bv->QueryAabbImpl(local, keys.data(), kMaxKeys), kMaxKeys);
					const auto* container = bv->GetContainer();
					if (!container) return;
					for (std::uint32_t i = 0; i < found; ++i) {
						RE::hkpShapeBuffer buffer;
						Collect(container->GetChildShape(keys[i], buffer), a_xf, a_lo, a_hi, a_job, a_depth + 1);
					}
					return;
				}
			case T::kList:
			case T::kCollection:
			case T::kCompressedMesh:
			case T::kExtendedMesh:
			case T::kTriangleCollection:
			case T::kConvexList:
				{
					const auto* container = a_shape->GetContainer();
					if (!container) {
						EmitAabbFallback(a_shape, a_xf, a_job);
						return;
					}
					int guard = 0;
					for (auto key = container->GetFirstKey(); key != RE::HK_INVALID_SHAPE_KEY && guard < 200000; key = container->GetNextKey(key), ++guard) {
						RE::hkpShapeBuffer buffer;
						const auto*        child = container->GetChildShape(key, buffer);
						if (!child) continue;
						RE::hkAabb box;
						child->GetAabbImpl(*reinterpret_cast<const RE::hkTransform*>(a_xf), 0.0f, box);
						float lo[3], hi[3];
						HkAabbToMc(box, k, lo, hi);
						if (Overlaps(lo, hi, a_lo, a_hi)) Collect(child, a_xf, a_lo, a_hi, a_job, a_depth + 1);
					}
					return;
				}
			case T::kTriangle:
				{
					Tri tri{};
					for (int v = 0; v < 3; ++v) {
						float w[3];
						XfPoint(a_xf, Vec(a_shape, 0x30 + v * 0x10), w);
						HkToMc(w, k, tri.v + v * 3);
					}
					if (Finite(tri.v, 9)) a_job.tris.push_back(tri);
					return;
				}
			case T::kBox:
				{
					const float* half = Vec(a_shape, 0x30);
					const float  radius = Field<float>(a_shape, 0x20);
					Obb          obb{};
					float        center[3];
					const float  zero[3] = { 0, 0, 0 };
					XfPoint(a_xf, zero, center);
					HkToMc(center, k, obb.c);
					for (int i = 0; i < 3; ++i) {
						HkDirToMc(a_xf + i * 4, obb.axis[i]);
						obb.half[i] = (half[i] + radius) * k;
					}
					if (Finite(obb.c, 3) && Finite(obb.half, 3)) a_job.boxes.push_back(obb);
					return;
				}
			case T::kCapsule:
			case T::kSphere:
				{
					const float radius = Field<float>(a_shape, 0x20);
					Capsule     cap{};
					float       w[3];
					const float zero[3] = { 0, 0, 0 };
					XfPoint(a_xf, type == T::kCapsule ? Vec(a_shape, 0x30) : zero, w);
					HkToMc(w, k, cap.a);
					XfPoint(a_xf, type == T::kCapsule ? Vec(a_shape, 0x40) : zero, w);
					HkToMc(w, k, cap.b);
					cap.r = radius * k;
					if (Finite(cap.a, 3) && Finite(cap.b, 3) && std::isfinite(cap.r) && cap.r < 1000.0f) a_job.capsules.push_back(cap);
					return;
				}
			case T::kConvexVertices:
				{
					const auto& planes = *reinterpret_cast<const RE::hkArray<RE::hkVector4>*>(reinterpret_cast<const std::uint8_t*>(a_shape) + 0x78);
					const float radius = Field<float>(a_shape, 0x20);
					if (planes.size() <= 0 || planes.size() > 512) {
						EmitAabbFallback(a_shape, a_xf, a_job);
						return;
					}
					Convex     cvx{};
					RE::hkAabb box;
					a_shape->GetAabbImpl(*reinterpret_cast<const RE::hkTransform*>(a_xf), 0.0f, box);
					HkAabbToMc(box, k, cvx.lo, cvx.hi);
					for (std::int32_t i = 0; i < planes.size(); ++i) {
						alignas(16) float p[4];
						_mm_store_ps(p, planes.data()[i].quad);
						float nw[3];
						XfDir(a_xf, p, nw);
						const float dw = p[3] - (nw[0] * a_xf[12] + nw[1] * a_xf[13] + nw[2] * a_xf[14]) - radius;
						float       nm[3];
						HkDirToMc(nw, nm);
						cvx.planes.push_back({ nm[0], nm[1], nm[2], dw * k });
					}
					if (Finite(cvx.lo, 3) && Finite(cvx.hi, 3)) a_job.convexes.push_back(std::move(cvx));
					return;
				}
			case T::kConvexTransform:
			case T::kConvexTranslate:
				{
					const auto*       child = Field<const RE::hkpShape*>(a_shape, 0x30);
					alignas(16) float local[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
					if (type == T::kConvexTransform) std::memcpy(local, Vec(a_shape, 0x40), sizeof(local));
					else std::memcpy(local + 12, Vec(a_shape, 0x40), sizeof(float) * 3);
					if (!child || !XfLooksValid(local)) {
						EmitAabbFallback(a_shape, a_xf, a_job);
						return;
					}
					alignas(16) float composed[16];
					XfCompose(a_xf, local, composed);
					Collect(child, composed, a_lo, a_hi, a_job, a_depth + 1);
					return;
				}
			case T::kTransform:
				{
					const auto*       child = Field<const RE::hkpShape*>(a_shape, 0x28);
					alignas(16) float local[16];
					std::memcpy(local, Vec(a_shape, 0x50), sizeof(local));
					if (!child || !XfLooksValid(local)) {
						EmitAabbFallback(a_shape, a_xf, a_job);
						return;
					}
					alignas(16) float composed[16];
					XfCompose(a_xf, local, composed);
					Collect(child, composed, a_lo, a_hi, a_job, a_depth + 1);
					return;
				}
			default:
				LogOnce(static_cast<int>(type), [&] {
					SKSE::log::info("Collision: Havok shape type {} handled as its bounding box (convex: {})", static_cast<int>(type), a_shape->IsConvex());
				});
				if (a_shape->IsConvex()) EmitAabbFallback(a_shape, a_xf, a_job);
				return;
			}
		}

		void GatherBodies(RE::hkpWorld* a_world)
		{
			gBodies.clear();
			const float k = BlocksPerHavok();
			auto addIsland = [&](RE::hkpSimulationIsland* a_island) {
				if (!a_island) return;
				auto& entities = a_island->entities;
				for (std::int32_t i = 0; i < entities.size(); ++i) {
					auto* entity = entities.data()[i];
					if (!entity) continue;
					const auto& collidable = entity->collidable;
					if (!Included(collidable.GetCollisionLayer())) continue;
					const auto* shape = collidable.shape;
					const auto* xf = static_cast<const float*>(collidable.motion);
					if (!shape || !xf || !Finite(xf, 16)) continue;
					RE::hkAabb box;
					if (!GuardedAabb(shape, xf, box)) continue;
					Body body{ shape, xf, {}, {}, collidable.GetCollisionLayer() == RE::COL_LAYER::kStairHelper };
					HkAabbToMc(box, k, body.lo, body.hi);
					if (Finite(body.lo, 3) && Finite(body.hi, 3)) gBodies.push_back(body);
				}
			};
			addIsland(a_world->fixedIsland);
			for (std::int32_t i = 0; i < a_world->activeSimulationIslands.size(); ++i) addIsland(a_world->activeSimulationIslands.data()[i]);
			for (std::int32_t i = 0; i < a_world->inactiveSimulationIslands.size(); ++i) addIsland(a_world->inactiveSimulationIslands.data()[i]);
		}

		void Harvest(int a_rx, int a_ry, int a_rz)
		{
			Job job{};
			job.rx = a_rx;
			job.ry = a_ry;
			job.rz = a_rz;
			job.epoch = gEpoch.load();
			const float margin = 0.25f;
			const float lo[3] = { float(a_rx * kRegionSize) - margin, float(a_ry * kRegionSize) - margin, float(a_rz * kRegionSize) - margin };
			const float hi[3] = { float((a_rx + 1) * kRegionSize) + margin, float((a_ry + 1) * kRegionSize) + margin, float((a_rz + 1) * kRegionSize) + margin };
			static constexpr CollectFn collect = [](const RE::hkpShape* a_shape, const float* a_xf, const float* a_lo, const float* a_hi, void* a_job) {
				Collect(a_shape, a_xf, a_lo, a_hi, *static_cast<Job*>(a_job), 0);
			};
			Job helpers{};
			for (const auto& body : gBodies) {
				if (!Overlaps(body.lo, body.hi, lo, hi)) continue;
				if (!GuardedCall(collect, body.shape, body.xf, lo, hi, body.helper ? &helpers : &job)) {
					LogOnce(-1, [&] { SKSE::log::warn("Collision: faulted reading a Havok shape (type {}); skipping it", static_cast<int>(body.shape->type)); });
				}
			}
			// Stair ramps become triangles here, kept apart so they are sent with the stair-helper flag.
			TriangulateInto(helpers, job.helperTris);
			std::scoped_lock lock(gMutex);
			gQueue.push_back(std::move(job));
			gWake.notify_one();
		}

		// Boxes, capsules (as boxes) and convex hulls -> triangles, plus the job's own triangles. Primitives are solid, so
		// their triangles are wound to face outward.
		void TriangulateInto(const Job& a_src, std::vector<Tri>& a_out)
		{
		a_out.insert(a_out.end(), a_src.tris.begin(), a_src.tris.end());
		const float* centre = nullptr;   // outward = away from here
		const float* outward = nullptr;  // or along this
		auto emit = [&](const float* a, const float* b, const float* c) {
			Tri   t{ { a[0], a[1], a[2], b[0], b[1], b[2], c[0], c[1], c[2] } };
			float e1[3], e2[3], n[3];
			Sub(b, a, e1);
			Sub(c, a, e2);
			Cross(e1, e2, n);
			float dir[3] = { 0, 0, 0 };
			if (outward) std::memcpy(dir, outward, sizeof(dir));
			else if (centre) {
				for (int i = 0; i < 3; ++i) dir[i] = (a[i] + b[i] + c[i]) / 3.0f - centre[i];
			}
			if (Dot(n, dir) < 0.0f) std::swap_ranges(t.v + 3, t.v + 6, t.v + 6);
			a_out.push_back(t);
		};
		auto quad = [&](const float* a, const float* b, const float* c, const float* d) {
			emit(a, b, c);
			emit(a, c, d);
		};
		auto box = [&](const float* c, const float (*axis)[3], const float* half) {
			float corner[8][3];
			for (int i = 0; i < 8; ++i) {
				const float sx = (i & 1) ? 1.0f : -1.0f, sy = (i & 2) ? 1.0f : -1.0f, sz = (i & 4) ? 1.0f : -1.0f;
				for (int k = 0; k < 3; ++k) corner[i][k] = c[k] + axis[0][k] * half[0] * sx + axis[1][k] * half[1] * sy + axis[2][k] * half[2] * sz;
			}
			quad(corner[0], corner[1], corner[3], corner[2]);
			quad(corner[4], corner[5], corner[7], corner[6]);
			quad(corner[0], corner[1], corner[5], corner[4]);
			quad(corner[2], corner[3], corner[7], corner[6]);
			quad(corner[0], corner[2], corner[6], corner[4]);
			quad(corner[1], corner[3], corner[7], corner[5]);
		};
		for (const auto& b : a_src.boxes) {
			centre = b.c;
			box(b.c, b.axis, b.half);
		}
		for (const auto& cap : a_src.capsules) {
			float ab[3];
			Sub(cap.b, cap.a, ab);
			const float len = std::sqrt(Dot(ab, ab));
			float       axis[3][3]{};
			if (len > 1e-4f) {
				for (int k = 0; k < 3; ++k) axis[2][k] = ab[k] / len;
			} else {
				axis[2][1] = 1.0f;
			}
			const float ref[3] = { std::fabs(axis[2][1]) < 0.9f ? 0.0f : 1.0f, std::fabs(axis[2][1]) < 0.9f ? 1.0f : 0.0f, 0.0f };
			Cross(ref, axis[2], axis[0]);
			const float l0 = std::sqrt(Dot(axis[0], axis[0]));
			for (int k = 0; k < 3; ++k) axis[0][k] /= l0;
			Cross(axis[2], axis[0], axis[1]);
			const float c[3] = { (cap.a[0] + cap.b[0]) * 0.5f, (cap.a[1] + cap.b[1]) * 0.5f, (cap.a[2] + cap.b[2]) * 0.5f };
			const float half[3] = { cap.r, cap.r, len * 0.5f + cap.r };
			centre = c;
			box(c, axis, half);
		}
		// Convex hull from planes: clip a big square on each plane by all the other planes.
		centre = nullptr;
		for (const auto& cvx : a_src.convexes) {
			const float ex = cvx.hi[0] - cvx.lo[0], ey = cvx.hi[1] - cvx.lo[1], ez = cvx.hi[2] - cvx.lo[2];
			const float diag = std::sqrt(ex * ex + ey * ey + ez * ez) + 1.0f;
			const float mid[3] = { (cvx.lo[0] + cvx.hi[0]) * 0.5f, (cvx.lo[1] + cvx.hi[1]) * 0.5f, (cvx.lo[2] + cvx.hi[2]) * 0.5f };
			for (std::size_t i = 0; i < cvx.planes.size(); ++i) {
				const auto& pl = cvx.planes[i];
				const float n[3] = { pl[0], pl[1], pl[2] };
				const float nl = std::sqrt(Dot(n, n));
				if (nl < 1e-6f) continue;
				const float dist = (Dot(n, mid) + pl[3]) / (nl * nl);
				const float o[3] = { mid[0] - n[0] * dist, mid[1] - n[1] * dist, mid[2] - n[2] * dist };
				const float ref[3] = { std::fabs(n[1]) < 0.9f * nl ? 0.0f : 1.0f, std::fabs(n[1]) < 0.9f * nl ? 1.0f : 0.0f, 0.0f };
				float       t1[3], t2[3];
				Cross(ref, n, t1);
				const float lt = std::sqrt(Dot(t1, t1));
				for (int k = 0; k < 3; ++k) t1[k] /= lt;
				Cross(n, t1, t2);
				const float l2 = std::sqrt(Dot(t2, t2));
				for (int k = 0; k < 3; ++k) t2[k] /= l2;
				std::vector<std::array<float, 3>> poly;
				const float sgn1[4] = { -1, 1, 1, -1 }, sgn2[4] = { -1, -1, 1, 1 };
				for (int q = 0; q < 4; ++q) {
					const float s1 = sgn1[q] * diag, s2 = sgn2[q] * diag;
					poly.push_back({ o[0] + t1[0] * s1 + t2[0] * s2, o[1] + t1[1] * s1 + t2[1] * s2, o[2] + t1[2] * s1 + t2[2] * s2 });
				}
				for (std::size_t j = 0; j < cvx.planes.size() && poly.size() >= 3; ++j) {
					if (j == i) continue;
					const auto&                       cp = cvx.planes[j];
					std::vector<std::array<float, 3>> out;
					for (std::size_t v = 0; v < poly.size(); ++v) {
						const auto& A = poly[v];
						const auto& B = poly[(v + 1) % poly.size()];
						const float da = cp[0] * A[0] + cp[1] * A[1] + cp[2] * A[2] + cp[3];
						const float db = cp[0] * B[0] + cp[1] * B[1] + cp[2] * B[2] + cp[3];
						if (da <= 0.0f) out.push_back(A);
						if ((da <= 0.0f) != (db <= 0.0f)) {
							const float t = da / (da - db);
							out.push_back({ A[0] + (B[0] - A[0]) * t, A[1] + (B[1] - A[1]) * t, A[2] + (B[2] - A[2]) * t });
						}
					}
					poly.swap(out);
				}
				outward = n;
				for (std::size_t v = 1; v + 1 < poly.size(); ++v) emit(poly[0].data(), poly[v].data(), poly[v + 1].data());
				outward = nullptr;
			}
		}
		}
		void Send(const std::vector<std::uint8_t>& a_payload, AvatarLink::ColType a_type)
		{
			for (int attempt = 0; attempt < 2000; ++attempt) {
				if (AvatarLink::WriteCollision(a_type, a_payload.data(), static_cast<std::uint32_t>(a_payload.size()))) return;
				std::this_thread::sleep_for(1ms);  // the ring is full: Minecraft is behind (or not running)
			}
			if (gDropped.fetch_add(1) < 5) SKSE::log::warn("Collision: the ring stayed full; dropped a message");
		}

		void SendTriangles(const Job& a_job)
		{
			std::vector<Tri> solid;
			TriangulateInto(a_job, solid);
			const float lo[3] = { float(a_job.rx * kRegionSize) - 0.5f, float(a_job.ry * kRegionSize) - 0.5f, float(a_job.rz * kRegionSize) - 0.5f };
			const float hi[3] = { lo[0] + kRegionSize + 1.0f, lo[1] + kRegionSize + 1.0f, lo[2] + kRegionSize + 1.0f };
			std::vector<ColTri> out;
			out.reserve(solid.size() + a_job.helperTris.size());
			auto add = [&](const Tri& a_tri, std::uint32_t a_flags) {
				float tlo[3], thi[3];
				for (int k = 0; k < 3; ++k) {
					tlo[k] = std::min({ a_tri.v[k], a_tri.v[3 + k], a_tri.v[6 + k] });
					thi[k] = std::max({ a_tri.v[k], a_tri.v[3 + k], a_tri.v[6 + k] });
				}
				if (Overlaps(tlo, thi, lo, hi) && Finite(a_tri.v, 9)) {
					ColTri t{};
					std::memcpy(t.v, a_tri.v, sizeof(t.v));
					t.flags = a_flags;
					out.push_back(t);
				}
			};
			for (const auto& t : solid) add(t, 0);
			for (const auto& t : a_job.helperTris) add(t, kTriStairHelper);
			ColRegion header{};
			header.minX = a_job.rx * kRegionSize;
			header.minY = a_job.ry * kRegionSize;
			header.minZ = a_job.rz * kRegionSize;
			header.maxX = header.minX + kRegionSize - 1;
			header.maxY = header.minY + kRegionSize - 1;
			header.maxZ = header.minZ + kRegionSize - 1;
			header.epoch = a_job.epoch;
			header.count = static_cast<std::uint32_t>(out.size());
			std::vector<std::uint8_t> payload(sizeof(header) + out.size() * sizeof(ColTri));
			std::memcpy(payload.data(), &header, sizeof(header));
			if (!out.empty()) std::memcpy(payload.data() + sizeof(header), out.data(), out.size() * sizeof(ColTri));
			Send(payload, AvatarLink::kColTris);
			gTrianglesSent += out.size();
			++gRegionsSent;
		}

		void WorkerLoop()
		{
			while (true) {
				Job job;
				{
					std::unique_lock lock(gMutex);
					gWake.wait(lock, [] { return !gQueue.empty(); });
					job = std::move(gQueue.front());
					gQueue.pop_front();
				}
				try {
					if (job.clear) {
						std::vector<std::uint8_t> payload(4);
						std::memcpy(payload.data(), &job.epoch, 4);
						Send(payload, AvatarLink::kColClear);
					} else if (job.epoch == gEpoch.load()) {
						SendTriangles(job);
					}
				} catch (const std::exception& e) {
					SKSE::log::error("Collision worker: {}", e.what());
				}
			}
		}
	}

	void Start()
	{
		for (int dx = -kRadius; dx <= kRadius; ++dx) {
			for (int dz = -kRadius; dz <= kRadius; ++dz) {
				for (int dy = -kBelow; dy <= kAbove; ++dy) gOffsets.push_back({ dx, dy, dz });
			}
		}
		std::ranges::sort(gOffsets, {}, [](const auto& o) { return o[0] * o[0] + o[2] * o[2] + o[1] * o[1] * 2; });
		std::thread(WorkerLoop).detach();
		SKSE::log::info("Collision: ready ({} regions of {} blocks around Steve)", gOffsets.size(), kRegionSize);
	}

	void Reset(std::uint32_t a_epoch)
	{
		gEpoch = a_epoch;
		gHarvested.clear();
		std::scoped_lock lock(gMutex);
		gQueue.clear();
		Job job{};
		job.clear = true;
		job.epoch = a_epoch;
		gQueue.push_back(std::move(job));
		gWake.notify_one();
	}

	void Update(const McSpace::Vec& a_mc)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* cell = player ? player->GetParentCell() : nullptr;
		auto* bhk = cell ? cell->GetbhkWorld() : nullptr;
		auto* world = bhk ? bhk->GetWorld1() : nullptr;
		if (!world) return;

		const int  prx = static_cast<int>(std::floor(a_mc.x / kRegionSize));
		const int  pry = static_cast<int>(std::floor(a_mc.y / kRegionSize));
		const int  prz = static_cast<int>(std::floor(a_mc.z / kRegionSize));
		const auto now = Clock::now();
		int        done = 0;
		bool       gathered = false;
		for (const auto& o : gOffsets) {
			const int  rx = prx + o[0], ry = pry + o[1], rz = prz + o[2];
			const auto key = RegionKey(rx, ry, rz);
			const auto it = gHarvested.find(key);
			const bool isNear = std::abs(o[0]) <= 1 && std::abs(o[2]) <= 1 && o[1] >= -1 && o[1] <= 0;
			if (it != gHarvested.end() && !(isNear && now - it->second > kRefreshNear)) continue;
			{
				RE::BSReadLockGuard lock(bhk->worldLock);
				if (!gathered) {
					GatherBodies(world);
					gathered = true;
				}
				Harvest(rx, ry, rz);
			}
			gHarvested[key] = now;
			if (++done >= kMaxHarvestsPerFrame || Clock::now() - now > kFrameBudget) break;
		}
		// Bound memory: drop the bookkeeping for far-away regions now and then.
		if (gHarvested.size() > gOffsets.size() * 4) gHarvested.clear();

		static auto nextReport = now + 10s;
		if (now >= nextReport) {
			nextReport = now + 10s;
			SKSE::log::info("Collision: {} regions and {} triangles sent so far", gRegionsSent.load(), gTrianglesSent.load());
		}
	}
}
