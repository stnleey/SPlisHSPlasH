#include "CheesemapSearch.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numeric>
#include <optional>

#include "cheesemap/maps/Dense.hpp"

using namespace SPH;

namespace
{
	using Point = std::array<Real, 3>;
	using Box = chs::Box<Point, 3>;
	using Cell = chs::Cell<Point>;

	/** Dense map which gives access to the box that is covered by its cells. */
	struct Grid : public chs::Dense<Point>
	{
		using chs::Dense<Point>::Dense;

		/** Box of the grid, extended by a margin. */
		Box extendedBox(const Real margin) const
		{
			Point lo = this->box_.min(), hi = this->box_.max();
			for (int d = 0; d < 3; d++)
			{
				lo[d] -= margin;
				hi[d] += margin;
			}
			return Box(std::make_pair(lo, hi));
		}
	};

	/** Candidates for the neighbors of the points in one cell: positions (3 Reals per point) and
	* ids, ordered by cell. This is the same layout as in CompactNSearch. */
	struct Candidates
	{
		std::vector<Real> x;
		std::vector<unsigned int> id, cellStart, hits;

		void clear()
		{
			x.clear();
			id.clear();
			cellStart.assign(1, 0u);
		}

		void add(const Point& p, const unsigned int i)
		{
			x.insert(x.end(), p.begin(), p.end());
			id.push_back(i);
		}

		void endCell() { cellStart.push_back(static_cast<unsigned int>(id.size())); }
	};

	/** Bounding box of the points in a cell, extended by the search radius. */
	Box searchBox(const Cell& cell, const Real radius)
	{
		Point lo = *cell[0], hi = *cell[0];
		Real maxCoord = 0;
		for (const Point* p : cell)
		{
			for (int d = 0; d < 3; d++)
			{
				lo[d] = std::min(lo[d], (*p)[d]);
				hi[d] = std::max(hi[d], (*p)[d]);
				maxCoord = std::max(maxCoord, std::abs((*p)[d]));
			}
		}
		// Rounding must not exclude a cell with a point that passes the distance test
		const Real r = static_cast<Real>(1.0001) * radius + 4 * std::numeric_limits<Real>::epsilon() * maxCoord;
		for (int d = 0; d < 3; d++)
		{
			lo[d] -= r;
			hi[d] += r;
		}
		return Box(std::make_pair(lo, hi));
	}

	bool contains(const Box& a, const Box& b)
	{
		return a.is_inside(b.min()) && a.is_inside(b.max());
	}

	bool overlap(const Box& a, const Box& b)
	{
		for (int d = 0; d < 3; d++)
		{
			if (a.max()[d] < b.min()[d] || b.max()[d] < a.min()[d])
				return false;
		}
		return true;
	}

	/** Cell of a point in an unbounded grid. The limit avoids an integer overflow. */
	std::array<int, 3> unboundedCell(const Point& p, const Real cellSize)
	{
		const Real limit = static_cast<Real>(1.0e9);
		std::array<int, 3> c;
		for (int d = 0; d < 3; d++)
			c[d] = static_cast<int>(std::clamp(std::floor(p[d] / cellSize), -limit, limit));
		return c;
	}

	/** Insert two zeros after each of the lower 21 bits. */
	std::uint64_t spreadBits(std::uint64_t v)
	{
		v &= 0x1fffff;
		v = (v | v << 32) & 0x1f00000000ffff;
		v = (v | v << 16) & 0x1f0000ff0000ff;
		v = (v | v << 8) & 0x100f00f00f00f00f;
		v = (v | v << 4) & 0x10c30c30c30c30c3;
		v = (v | v << 2) & 0x1249249249249249;
		return v;
	}

	std::uint64_t zValue(Real const* x, const Real cellSize)
	{
		std::uint64_t z = 0;
		for (int i = 0; i < 3; i++)
			z |= spreadBits(static_cast<std::uint64_t>(static_cast<std::int64_t>(std::floor(x[i] / cellSize)) + (1 << 20))) << i;
		return z;
	}
}

/** The positions are copied, since cheesemap stores pointers to the elements of a vector.
*
* The number of cells is limited, so points can be outside the grid. cheesemap keeps them in the
* closest cell at the border. This is fine for points close to the grid. But with points far away, such
* a cell can hold many points that are far apart. To avoid testing all of them, the points that are far
* away are also stored in a sorted list, and they are ignored in the cells.
*/
struct CheesemapSearch::PointSet::Map
{
	struct FarPoint
	{
		std::array<int, 3> cell;
		Point* point;
	};

	std::vector<Point> points;
	std::optional<Grid> grid;
	/** Box of the grid and its surroundings. All points outside this box are in farPoints. */
	Box nearBox = Box(Point{}, 0.0);
	/** Points that are far away from the grid, sorted by their cell in an unbounded grid */
	std::vector<FarPoint> farPoints;

	void update(Real const* x, const std::size_t nPoints, const Real radius)
	{
		points.resize(nPoints);
		const int n = static_cast<int>(nPoints);
		#pragma omp parallel for schedule(static) if(n > 10000)
		for (int i = 0; i < n; i++)
			points[i] = { x[3 * i], x[3 * i + 1], x[3 * i + 2] };

		farPoints.clear();
		if (!grid.has_value())
		{
			if (n == 0)
				return;
			// Only update() limits the number of cells, the constructor does not. So start with a
			// single point, update() then fits the grid to all points.
			std::vector<Point> firstPoint(1, points[0]);
			grid.emplace(firstPoint, static_cast<double>(radius));
		}
		grid->update(points, chs::flags::build::PARALLEL);
		nearBox = grid->extendedBox(4 * radius);

		#pragma omp parallel if(n > 10000)
		{
			std::vector<FarPoint> found;
			#pragma omp for schedule(static) nowait
			for (int i = 0; i < n; i++)
			{
				if (!nearBox.is_inside(points[i]))
					found.push_back({ unboundedCell(points[i], radius), &points[i] });
			}
			#pragma omp critical
			farPoints.insert(farPoints.end(), found.begin(), found.end());
		}
		// Also compare the pointers, so that the order does not depend on the threads
		std::sort(farPoints.begin(), farPoints.end(), [](const FarPoint& a, const FarPoint& b)
		{
			return a.cell != b.cell ? a.cell < b.cell : a.point < b.point;
		});
	}

	/** Collect all points in the box, and also some points close to it. */
	void collectCandidates(const Box& box, const Real radius, Candidates& candidates) const
	{
		const Point* const first = points.data();
		candidates.clear();
		if (farPoints.empty() || contains(nearBox, box))
		{
			grid->for_each_cell_in_box(box, [&](const Cell& cell)
			{
				for (const Point* p : cell)
					candidates.add(*p, static_cast<unsigned int>(p - first));
				candidates.endCell();
			});
			return;
		}

		if (overlap(nearBox, box))
		{
			grid->for_each_cell_in_box(box, [&](const Cell& cell)
			{
				for (const Point* p : cell)
				{
					if (nearBox.is_inside(*p))
						candidates.add(*p, static_cast<unsigned int>(p - first));
				}
				candidates.endCell();
			});
		}

		const std::array<int, 3> lo = unboundedCell(box.min(), radius);
		const std::array<int, 3> hi = unboundedCell(box.max(), radius);
		for (int i = lo[0]; i <= hi[0]; i++)
		{
			for (int j = lo[1]; j <= hi[1]; j++)
			{
				const std::array<int, 3> begin = { i, j, lo[2] }, end = { i, j, hi[2] };
				auto it = std::lower_bound(farPoints.begin(), farPoints.end(), begin,
					[](const FarPoint& p, const std::array<int, 3>& cell) { return p.cell < cell; });
				for (; it != farPoints.end() && it->cell <= end; ++it)
					candidates.add(*it->point, static_cast<unsigned int>(it->point - first));
			}
		}
		candidates.endCell();
	}
};

CheesemapSearch::CheesemapSearch(const Real radius) : m_radius(radius) {}

CheesemapSearch::~CheesemapSearch() = default;

unsigned int CheesemapSearch::add_point_set(Real const* x, const std::size_t n, const bool isDynamic,
	const bool searchNeighbors, const bool findNeighbors)
{
	PointSet d;
	d.m_x = x;
	d.m_n = n;
	d.m_dynamic = isDynamic;
	d.m_map = std::make_shared<PointSet::Map>();
	m_pointSets.push_back(std::move(d));

	// same behavior as CompactNSearch: existing point sets find the new one
	for (auto& row : m_active)
		row.push_back(findNeighbors);
	m_active.emplace_back(m_pointSets.size(), static_cast<unsigned char>(searchNeighbors));
	return static_cast<unsigned int>(m_pointSets.size() - 1);
}

void CheesemapSearch::resize_point_set(const unsigned int i, Real const* x, const std::size_t n)
{
	PointSet& d = m_pointSets[i];
	d.m_x = x;
	d.m_n = n;
	if (!d.m_dynamic)
		d.m_map->grid.reset();
}

void CheesemapSearch::set_active(const unsigned int i, const bool searchNeighbors, const bool findNeighbors)
{
	for (std::size_t j = 0; j < m_active.size(); j++)
	{
		m_active[j][i] = findNeighbors;
		m_active[i][j] = searchNeighbors;
	}
	m_active[i][i] = searchNeighbors && findNeighbors;
}

void CheesemapSearch::set_active(const bool active)
{
	for (auto& row : m_active)
		std::fill(row.begin(), row.end(), static_cast<unsigned char>(active));
}

void CheesemapSearch::set_radius(const Real radius)
{
	m_radius = radius;
	reset();
}

void CheesemapSearch::reset()
{
	for (PointSet& d : m_pointSets)
		d.m_map->grid.reset();
}

void CheesemapSearch::z_sort()
{
	for (PointSet& d : m_pointSets)
	{
		std::vector<std::uint64_t> z(d.m_n);
		for (std::size_t i = 0; i < d.m_n; i++)
			z[i] = zValue(d.m_x + 3 * i, m_radius);
		d.m_sortTable.resize(d.m_n);
		std::iota(d.m_sortTable.begin(), d.m_sortTable.end(), 0u);
		std::sort(d.m_sortTable.begin(), d.m_sortTable.end(), [&](const unsigned int a, const unsigned int b) { return z[a] < z[b]; });
	}
	// The caller reorders the positions. The grids of dynamic point sets are kept, since the next
	// update moves the points to their new cells.
	for (PointSet& d : m_pointSets)
	{
		if (!d.m_dynamic)
			d.m_map->grid.reset();
	}
}

void CheesemapSearch::update_point_sets()
{
	for (PointSet& d : m_pointSets)
	{
		if (d.m_dynamic || !d.m_map->grid.has_value())
			d.m_map->update(d.m_x, d.m_n, m_radius);
	}
}

void CheesemapSearch::find_neighbors(const bool pointsChanged)
{
	if (pointsChanged)
		update_point_sets();
	query();
}

void CheesemapSearch::query()
{
	const std::size_t nSets = m_pointSets.size();
	for (std::size_t i = 0; i < nSets; i++)
	{
		PointSet& d = m_pointSets[i];
		const int n = static_cast<int>(d.m_n);
		d.m_neighbors.resize(nSets);
		d.m_hasNeighbors.resize(nSets, 0);

		std::vector<std::size_t> targets;
		for (std::size_t j = 0; j < nSets; j++)
		{
			auto& lists = d.m_neighbors[j];
			lists.resize(d.m_n);
			const bool active = m_active[i][j] != 0;
			if (active || d.m_hasNeighbors[j])
			{
				#pragma omp parallel for schedule(static) if(n > 10000)
				for (int a = 0; a < n; a++)
				{
					lists[a].clear();
					if (active)
						lists[a].reserve(50);
				}
			}
			d.m_hasNeighbors[j] = active;
			if (active && m_pointSets[j].m_map->grid.has_value() && m_pointSets[j].m_n > 0)
				targets.push_back(j);
		}
		if (targets.empty() || !d.m_map->grid.has_value())
			continue;

		// Points of the same cell have almost the same candidates: collect them once per cell.
		// Points far away from the grid can also be far apart from each other, so they are handled one by
		// one after the cells.
		const auto& cells = d.m_map->grid->cells();
		const Box& nearBox = d.m_map->nearBox;
		const auto& farPoints = d.m_map->farPoints;
		const int nCells = static_cast<int>(cells.size());
		const int nFar = static_cast<int>(farPoints.size());
		const Point* const points = d.m_map->points.data();
		const Real r2 = m_radius * m_radius;
		#pragma omp parallel
		{
			Candidates candidates;
			Cell selected;

			#pragma omp for schedule(dynamic, 64)
			for (int c = 0; c < nCells + nFar; c++)
			{
				const Cell* cell = &selected;
				if (c < nCells)
					cell = &cells[c];
				else
					selected.assign(1, farPoints[c - nCells].point);
				if (cell->empty())
					continue;

				Box box = searchBox(*cell, m_radius);
				if (c < nCells && nFar > 0 && !contains(nearBox, box))
				{
					// This cell can also hold points that are far away
					selected.clear();
					std::copy_if(cells[c].begin(), cells[c].end(), std::back_inserter(selected), [&](const Point* p) { return nearBox.is_inside(*p); });
					if (selected.empty())
						continue;
					cell = &selected;
					box = searchBox(*cell, m_radius);
				}

				for (const std::size_t j : targets)
				{
					m_pointSets[j].m_map->collectCandidates(box, m_radius, candidates);
					if (candidates.id.empty())
						continue;

					candidates.hits.resize(std::max(candidates.hits.size(), candidates.id.size()));
					const Real* const candidateX = candidates.x.data();
					unsigned int* const hits = candidates.hits.data();

					for (const Point* p : *cell)
					{
						const unsigned int a = static_cast<unsigned int>(p - points);
						auto& list = d.m_neighbors[j][a];
						const Real xa0 = (*p)[0], xa1 = (*p)[1], xa2 = (*p)[2];

						for (std::size_t k = 0; k + 1 < candidates.cellStart.size(); k++)
						{
							// Same loop as the scalar version in CompactNSearch
							const unsigned int bBegin = candidates.cellStart[k];
							const unsigned int bEnd = candidates.cellStart[k + 1];
							unsigned int nHits = 0;
							for (unsigned int b = bBegin; b < bEnd; b++)
							{
								Real const* xb = &candidateX[3 * b];
								Real tmp = xa0 - xb[0];
								Real l2 = tmp * tmp;
								tmp = xa1 - xb[1];
								l2 += tmp * tmp;
								tmp = xa2 - xb[2];
								l2 += tmp * tmp;

								hits[nHits] = b;
								nHits += static_cast<unsigned int>(l2 < r2);
							}

							for (unsigned int h = 0; h < nHits; h++)
							{
								const unsigned int b = candidates.id[hits[h]];
								if (i != j || a != b)
									list.push_back(b);
							}
						}
					}
				}
			}
		}
	}
}
