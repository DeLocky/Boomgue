#include "Dungeon.hpp"
#include "../World/Level.hpp"
#include "../Utility/Rng.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <span>
#include <stdexcept>

namespace
{
	using Room = MapGenerator::Room;
	using Point = MapGenerator::Point;
	constexpr int loopCount = 3;
	constexpr int minRoomGap = 3;
	constexpr int maxBaseGap = 18;
	constexpr int maxCorridor = 24;
	constexpr int rows = Dungeon::figureRows;
	constexpr int maxAttempts = 96;

	constexpr Dungeon::Figure figures[Dungeon::figureCount] = {
		{{3, 4, 4, 3}}, // Arc
		{{3, 4, 3, 4}}, // Line
		{{3, 4, 4, 3}}, // Zig
		{{4, 3, 3, 4}}, // Rectangle
		{{2, 5, 5, 2}}, // Cross
		{{3, 4, 5, 2}}, // Ellipse
	};

	struct Route
	{
		std::vector<Point> cells; // Includes the two interior doorway cells.
		int turns;
	};

	struct Link
	{
		int from, to;
		bool shared;
		std::vector<Route> routes;
		int passages = 0;
	};

	int distance(Point a, Point b)
	{
		return std::abs(a.x - b.x) + std::abs(a.y - b.y);
	}

	int roomGap(const Room& a, const Room& b)
	{
		const int horizontal = std::max(a.left - b.left - b.width, b.left - a.left - a.width);
		const int vertical = std::max(a.top - b.top - b.height, b.top - a.top - a.height);
		return std::max(horizontal, vertical);
	}

	int roomDistance(const Room& a, const Room& b)
	{
		const int dx = std::max({0, a.left - b.left - b.width + 1, b.left - a.left - a.width + 1});
		const int dy = std::max({0, a.top - b.top - b.height + 1, b.top - a.top - a.height + 1});
		return dx + dy;
	}

	void enlargeFigure(Room& frame, std::span<Room> rooms, std::span<Room> bands,
		int targetArea, bool upper, int inward)
	{
		const float factor = std::sqrt(static_cast<float>(targetArea) / (frame.width * frame.height));
		const int width = static_cast<int>(std::ceil(frame.width * factor));
		const int height = static_cast<int>(std::ceil(frame.height * factor));
		const Room enlarged(frame.left - (width - frame.width) / 2,
			frame.top - (upper ? height - frame.height - inward : inward), width, height);
		const auto projectX = [&](float x)
		{
			return enlarged.left + (x - frame.left) * enlarged.width / frame.width;
		};
		const auto projectY = [&](float y)
		{
			return enlarged.top + (y - frame.top) * enlarged.height / frame.height;
		};
		for (auto& room : rooms)
		{
			room.left = static_cast<int>(std::round(projectX(room.left + room.width / 2.f) - room.width / 2.f));
			room.top = static_cast<int>(std::round(projectY(room.top + room.height / 2.f) - room.height / 2.f));
		}
		for (auto& band : bands)
		{
			const int left = static_cast<int>(std::round(projectX(static_cast<float>(band.left))));
			const int top = static_cast<int>(std::round(projectY(static_cast<float>(band.top))));
			const int right = static_cast<int>(std::round(projectX(static_cast<float>(band.left + band.width))));
			const int bottom = static_cast<int>(std::round(projectY(static_cast<float>(band.top + band.height))));
			band = {left, top, right - left, bottom - top};
		}
		frame = enlarged;
	}

	int distanceToRoom(Point p, const Room& room)
	{
		return distance(p, {std::clamp(p.x, room.left, room.left + room.width - 1),
			std::clamp(p.y, room.top, room.top + room.height - 1)});
	}

	// A corridor may touch its own doorway, but never a third room or another corridor.
	bool fitsRooms(const std::vector<Point>& cells, const std::vector<int>& owners, int width, int from, int to)
	{
		const auto owner = [&](Point cell) { return owners[cell.x + cell.y * width]; };
		for (std::size_t i = 1; i + 1 < cells.size(); ++i)
		{
			const bool first = i == 1;
			const bool last = i + 2 == cells.size();
			for (const auto& step : Direction::All)
			{
				const auto near = cells[i] + step;
				const int room = owner(near);
				if (room == -1)
					continue;
				if (step.x != 0 && step.y != 0)
				{
					if ((first && room == from) || (last && room == to))
						continue;
				}
				else if ((first && near == cells.front()) || (last && near == cells.back()))
					continue;
				return false;
			}
		}
		return true;
	}

	std::vector<Route> findRoutes(const Room& a, const Room& b, int from, int to, bool shared,
		const std::vector<int>& owners, int width, const Room& bounds, Rng& rng, int corridorLimit, bool corridorFeatures)
	{
		std::vector<Route> result;
		const int closest = roomDistance(a, b);
		if (closest > corridorLimit + 1)
			return result;
		const int limit = std::min(corridorLimit, closest + 8);
		std::vector<Point> path;
		const auto owner = [&](Point cell) { return owners[cell.x + cell.y * width]; };
		const auto search = [&](auto&& recurse, Point cell, Point initial, Point step, int turns) -> void
		{
			if (!bounds.contains(cell))
				return;
			const int room = owner(cell);
			const int length = static_cast<int>(path.size()) - 1;
			if (room == to)
			{
				if ((shared && length == 1 && turns == 0) || (!shared && length >= 3 && length <= limit))
				{
					path.push_back(cell);
					if (fitsRooms(path, owners, width, from, to))
						result.push_back({path, turns});
					path.pop_back();
				}
				return;
			}
			if (room != -1 || length >= limit || (shared && length == 1)
				|| length + distanceToRoom(cell, b) > limit)
				return;

			path.push_back(cell);
			for (const auto& next : Direction::Cardinal)
			{
				if (next == -step || (shared && next != step))
					continue;
				const int count = turns + (next != step);
				if (count <= 2 && (count < 2 || next == initial))
					recurse(recurse, cell + next, initial, next, count);
			}
			path.pop_back();
		};

		for (int y = a.top; y < a.top + a.height; ++y)
			for (int x = a.left; x < a.left + a.width; ++x)
			{
				const Point start(x, y);
				if (distanceToRoom(start, b) > limit + 1)
					continue;
				path.assign(1, start);
				for (const auto& step : Direction::Cardinal)
					if (!a.contains(start + step))
						search(search, start + step, step, step, 0);
			}

		rng.shuffle(result);
		std::stable_sort(result.begin(), result.end(), [&](const Route& left, const Route& right)
		{
			if (corridorLimit <= 18)
			{
				const auto cost = [&](const Route& route)
				{
					const int turnCost = corridorFeatures ? (route.turns == 2 ? 3 : -route.turns) : -2 * route.turns;
					return static_cast<int>(route.cells.size()) + turnCost;
				};
				const int leftCost = cost(left);
				const int rightCost = cost(right);
				return leftCost < rightCost;
			}
			return left.turns != right.turns ? left.turns < right.turns : left.cells.size() < right.cells.size();
		});
		return result;
	}

	bool isolated(const Level& map, const Route& route)
	{
		for (std::size_t i = 1; i + 1 < route.cells.size(); ++i)
		{
			const auto cell = route.cells[i];
			if (map.at(cell).type != Tile::Wall)
				return false;
			for (const auto& step : Direction::All)
			{
				const auto tile = map.at(cell + step).type;
				if (tile == Tile::Door || tile == Tile::Corridor)
					return false;
			}
		}
		return true;
	}

	void carve(Level& map, const Route& route)
	{
		for (std::size_t i = 1; i + 1 < route.cells.size(); ++i)
			map.at(route.cells[i]).type = (i == 1 || i + 2 == route.cells.size()) ? Tile::Door : Tile::Corridor;
	}

	void joinCorridors(Level& map, Rng& rng, const Room& bounds)
	{
		std::vector<Point> junctions;
		for (int y = bounds.top + 1; y < bounds.top + bounds.height - 1; ++y)
			for (int x = bounds.left + 1; x < bounds.left + bounds.width - 1; ++x)
			{
				const Point cell(x, y);
				if (map.at(cell).type != Tile::Wall)
					continue;
				const auto isCorridor = [&](Point offset) { return map.at(cell + offset).type == Tile::Corridor; };
				const bool horizontal = isCorridor({-1, 0}) && isCorridor({1, 0});
				const bool vertical = isCorridor({0, -1}) && isCorridor({0, 1});
				if (!(horizontal || vertical))
					continue;
				const auto touchesRoom = [&](Point offset)
				{
					const auto type = map.at(cell + offset).type;
					return type != Tile::Wall && type != Tile::Corridor;
				};
				if (std::none_of(Direction::All.begin(), Direction::All.end(), touchesRoom))
					junctions.push_back(cell);
			}
		rng.shuffle(junctions);
		if (junctions.empty())
			return;
		map.at(junctions.front()).type = Tile::Corridor;
		for (const auto& cell : junctions)
			if (distance(cell, junctions.front()) >= 6)
			{
				map.at(cell).type = Tile::Corridor;
				break;
			}
	}

	bool addCorridorFeature(Level& map, Rng& rng, const Room& bounds, bool maze)
	{
		std::vector<Point> corridors;
		for (int y = bounds.top + 1; y < bounds.top + bounds.height - 1; ++y)
			for (int x = bounds.left + 1; x < bounds.left + bounds.width - 1; ++x)
				if (map.at(x, y).type == Tile::Corridor)
					corridors.emplace_back(x, y);
		rng.shuffle(corridors);
		const int size = maze ? 7 : rng.getInt(3, 4);
		for (const Point start : corridors)
			for (const auto& forward : Direction::Cardinal)
			{
				const Point across(-forward.y, forward.x);
				const auto cellAt = [&](int x, int y) { return start + across * x + forward * y; };
				bool clear = true;
				for (int y = 0; y <= size && clear; ++y)
					for (int x = -1; x <= size; ++x)
					{
						const auto p = cellAt(x, y);
						const bool entrance = y == 0 && x >= 0 && x < (maze ? 1 : size);
						if (!bounds.contains(p) || (entrance ? map.at(p).type != Tile::Corridor
							: (y != 0 && map.at(p).type != Tile::Wall)))
						{
							clear = false;
							break;
						}
					}
				if (!clear)
					continue;

				if (!maze)
				{
					// The existing straight segment is one side of the loop.
					for (int y = 1; y < size; ++y)
						for (int x = 0; x < size; ++x)
							if (x == 0 || x == size - 1 || y == size - 1)
								map.at(cellAt(x, y)).type = Tile::Corridor;
					return true;
				}

				// Grow a bounded winding maze using the original two-cell DFS and turn chance.
				std::vector<Point> stack{{0, 1}};
				Point previous{};
				map.at(cellAt(0, 1)).type = Tile::Corridor;
				while (!stack.empty())
				{
					const auto current = stack.back();
					std::vector<Point> choices;
					for (const auto& step : Direction::Cardinal)
					{
						const auto next = current + step * 2;
						if (next.x >= 0 && next.x < size && next.y >= 1 && next.y < size
							&& map.at(cellAt(next.x, next.y)).type == Tile::Wall
							&& (next.y != 1 || next.x == 0 || map.at(cellAt(next.x, 0)).type == Tile::Wall)
							&& (current.y != 1 || step.y != 0 || map.at(cellAt(current.x + step.x, 0)).type == Tile::Wall))
							choices.push_back(step);
					}
					if (choices.empty())
					{
						stack.pop_back();
						previous = {};
						continue;
					}
					if (std::find(choices.begin(), choices.end(), previous) == choices.end() || rng.getInt(100) < 35)
						previous = rng.getOne(choices);
					const auto middle = current + previous;
					const auto next = middle + previous;
					map.at(cellAt(middle.x, middle.y)).type = Tile::Corridor;
					map.at(cellAt(next.x, next.y)).type = Tile::Corridor;
					stack.push_back(next);
				}
				return true;
			}
		return false;
	}

	bool validShape(const Route& route, bool shared)
	{
		const auto length = route.cells.size() - 2;
		if (shared ? length != 1 : (length < 3 || length > maxCorridor))
			return false;
		std::vector<Point> segments;
		for (std::size_t i = 1; i < route.cells.size(); ++i)
		{
			const auto step = route.cells[i] - route.cells[i - 1];
			if (distance(step, {}) != 1 || std::find(route.cells.begin(), route.cells.begin() + i, route.cells[i]) != route.cells.begin() + i)
				return false;
			if (segments.empty() || segments.back() != step)
				segments.push_back(step);
		}
		if (segments.size() != static_cast<std::size_t>(route.turns + 1))
			return false;
		return shared ? route.turns == 0 : (segments.size() < 3 || (segments.size() == 3 && segments.front() == segments.back()));
	}

	bool buildGraph(Level& map, Rng& rng, const std::vector<Room>& rooms, const std::vector<std::pair<int, int>>& shared,
		int leaf, int leafNeighbor, const Room& bounds, const std::vector<std::pair<int, int>>& requiredLinks, int corridorLimit, bool corridorFeatures)
	{
		const int roomCount = static_cast<int>(rooms.size());
		std::vector<int> owners(map.width * map.height, -1);
		for (int i = 0; i < roomCount; ++i)
		{
			const auto& room = rooms[i];
			if (!bounds.contains(room.left, room.top)
				|| !bounds.contains(room.left + room.width - 1, room.top + room.height - 1))
				return false;
			for (int y = room.top; y < room.top + room.height; ++y)
				for (int x = room.left; x < room.left + room.width; ++x)
				{
					auto& owner = owners[x + y * map.width];
					if (owner != -1)
						return false;
					owner = i;
					map.at(x, y).type = Tile::Floor;
				}
		}

		std::vector<Link> links;
		for (int a = 0; a < roomCount; ++a)
			for (int b = a + 1; b < roomCount; ++b)
			{
				const bool direct = std::find(shared.begin(), shared.end(), std::make_pair(a, b)) != shared.end();
				const int gap = roomGap(rooms[a], rooms[b]);
				if (gap < (direct ? 1 : minRoomGap))
					return false;
				if ((a == leaf && b != leafNeighbor) || (b == leaf && a != leafNeighbor)
					|| gap > corridorLimit)
					continue;
				auto routes = findRoutes(rooms[a], rooms[b], a, b, direct, owners, map.width, bounds, rng, corridorLimit, corridorFeatures);
				if (!routes.empty())
					links.push_back({a, b, direct, std::move(routes)});
			}
		rng.shuffle(links);
		std::stable_sort(links.begin(), links.end(), [](const Link& a, const Link& b)
		{
			if (a.shared != b.shared)
				return a.shared;
			if (a.routes.front().turns != b.routes.front().turns)
				return a.routes.front().turns < b.routes.front().turns;
			return a.routes.front().cells.size() < b.routes.front().cells.size();
		});

		std::vector<int> component(roomCount);
		std::iota(component.begin(), component.end(), 0);
		const auto attach = [&](Link& link)
		{
			const auto route = std::find_if(link.routes.begin(), link.routes.end(),
				[&](const Route& candidate) { return isolated(map, candidate); });
			if (route == link.routes.end() || !validShape(*route, link.shared))
				return false;
			carve(map, *route);
			++link.passages;
			return true;
		};
		int treeEdges = 0;
		int directEdges = 0;
		int loops = 0;
		const auto registerEdge = [&](const Link& link)
		{
			const int source = component[link.from], target = component[link.to];
			if (source == target)
				++loops;
			else
			{
				std::replace(component.begin(), component.end(), target, source);
				++treeEdges;
			}
			directEdges += link.shared;
		};
		for (auto& link : links)
			if (link.shared && attach(link))
				registerEdge(link);
		if (directEdges != static_cast<int>(shared.size()))
			return false;

		for (const auto& pair : requiredLinks)
		{
			const auto link = std::find_if(links.begin(), links.end(), [&](const Link& candidate)
			{
				return candidate.from == pair.first && candidate.to == pair.second;
			});
			if (link == links.end())
				return false;
			if (link->passages == 0)
			{
				if (!attach(*link))
					return false;
				registerEdge(*link);
			}
		}

		for (auto& link : links)
			if (component[link.from] != component[link.to] && attach(link))
				registerEdge(link);
		if (treeEdges != roomCount - 1 || loops > loopCount)
			return false;
		if (loops == loopCount)
			return true;

		for (int existing = 0; existing < 2; ++existing)
			for (auto& link : links)
				if (link.passages == existing && !link.shared && link.from != leaf && link.to != leaf
					&& attach(link) && ++loops == loopCount)
					return true;
		return false;
	}
}

float Dungeon::guideAxis(int type, float heightFraction)
{
	if (type == 0)
		return 0.24f * std::sin(heightFraction * 3.14159265f);
	if (type == 2)
	{
		const float position = heightFraction * 3.f;
		const int segment = std::min(static_cast<int>(position), 2);
		const float offset = position - segment;
		return (segment % 2 == 0 ? 1.f : -1.f) * (0.44f * offset - 0.22f);
	}
	return 0.f;
}

float Dungeon::spineHeight(int type, float widthFraction, int direction)
{
	return type == 0 ? 0.5f + direction * 0.36f * std::sin(widthFraction * 3.14159265f) : 0.5f;
}

sf::Vector2f Dungeon::zigVertex(int index, int direction)
{
	const bool upper = (index % 2 == 0) == (direction > 0);
	return {index / 3.f, upper ? 0.18f : 0.78f};
}

bool Dungeon::generateLayout(bool milestone, int figure, int secondary, int roomCount, int turnedGuide)
{
	map->rooms.clear();
	map->secretRooms.clear();
	map->generationBands.clear();
	map->generationFrames.clear();
	fill(Tile::Wall);

	// Glyph cells are half as wide as they are tall. Double room widths,
	// but measure walking distances and passage widths in actual game cells.
	const auto available = map->roomArea();
	const int width = available.width;
	const int heightLimit = std::min(40, available.height);
	const Room area(available.left + (available.width - width) / 2,
		available.top + (available.height - heightLimit) / 2, width, heightLimit);
	const Room bounds(available.left - 6, available.top - 3, available.width + 12, available.height + 6);
	auto guide = figures[figure];
	for (int row = rowsPerGuide; row < rows; ++row)
	{
		guide.rooms[row] = figures[secondary].rooms[row];
	}
	const auto perimeterShape = [](int shape) { return shape == 3 || shape == 5; };
	const std::array<int, 2> shapes{figure, secondary};
	const std::array<bool, 2> perimeterGroups{perimeterShape(figure), perimeterShape(secondary)};
	int count = std::accumulate(guide.rooms.begin(), guide.rooms.end(), 0);
	while (count != roomCount)
	{
		std::vector<int> candidates;
		for (int row = 0; row < rows; ++row)
		{
			const int group = row / rowsPerGuide;
			const int start = group * rowsPerGuide;
			const int groupSize = guide.rooms[start] + guide.rooms[start + 1];
			const bool crossAtMinimum = shapes[group] == 4 && groupSize <= 5;
			const bool baseAtMaximum = group == 0 && groupSize >= 7;
			if (count < roomCount ? guide.rooms[row] < 5 && !baseAtMaximum
				: !crossAtMinimum && guide.rooms[row] > (row == 0 && milestone && perimeterGroups[0] ? 3 : 2))
				candidates.push_back(row);
		}
		if (candidates.empty())
			return false;
		const int row = rng->getOne(candidates);
		const int change = count < roomCount ? 1 : -1;
		guide.rooms[row] += change;
		count += change;
	}
	const int bend = rng->getBool() ? 1 : -1;
	const int secondBend = (milestone && secondary == 2) || rng->getBool() ? 1 : -1;
	const int groupShift = rng->getInt(-6, 6);
	const int boundary = guide.rooms[0] + guide.rooms[1];
	const int leaf = milestone ? (figure <= 2 || figure == 4 || rng->getBool() ? 0 : guide.rooms.front() - 1) : -1;
	const int leafNeighbor = figure == 4 ? 2 : (leaf == 0 ? 1 : leaf - 1);
	const int bossRoom = milestone ? (secondary == 4 ? boundary + 4 : secondary == 2 ? boundary + 3
		: roomCount - guide.rooms.back() + rng->getInt(guide.rooms.back())) : -1;
	std::vector<int> seams;
	int start = 0;
	for (int row = 0; row < rows; ++row)
	{
		const int slots = guide.rooms[row];
		const int shape = shapes[row / rowsPerGuide];
		if (shape == 3 || shape == 5 || shape <= 1)
		{
			for (int i = start; i < start + slots - 1; ++i)
				seams.push_back(i);
			if (row % rowsPerGuide == 0 && shape <= 1)
				seams.push_back(start + slots - 1);
		}
		start += slots;
	}
	rng->shuffle(seams);
	const std::size_t sharedDoors = corridorFeatures ? rng->getInt(2, 4) : (linkedCorridors ? 2 : 1);
	if (seams.size() > sharedDoors)
		seams.resize(sharedDoors);

	std::array<int, rows> rowHeights{};
	std::array<int, rows - 1> rowGaps{};
	for (int row = 0; row < rows; ++row)
		rowHeights[row] = rng->getInt(4, row < rowsPerGuide ? 5 : 7);
	rowGaps = {rng->getInt(5, 6), rng->getInt(5, 6), rng->getInt(7, 8)};
	if (milestone)
		rowHeights.back() = 11;
	const int totalHeight = std::accumulate(rowHeights.begin(), rowHeights.end(), 0)
		+ std::accumulate(rowGaps.begin(), rowGaps.end(), 0);
	const int xCenter = area.left + area.width / 2 + rng->getInt(-5, 5);
	int y = area.top + std::max(0, (area.height - totalHeight) / 2);

	struct Band
	{
		std::vector<Room> rooms;
		std::vector<int> gaps;
		int firstId;
		int top;
		int height;
		int firstCore = 0;
		int lastCore;

		int span(int first, int end) const
		{
			int width = 0;
			for (int i = first; i < end; ++i)
				width += rooms[i].width + (i + 1 < end ? gaps[i] : 0);
			return width;
		}
	};

	std::array<Band, rows> bands;
	std::vector<std::pair<int, int>> direct;
	int id = 0;
	for (int row = 0; row < rows; ++row)
	{
		auto& band = bands[row];
		const int slots = guide.rooms[row];
		const bool perimeter = perimeterGroups[row / rowsPerGuide];
		const bool spine = shapes[row / rowsPerGuide] <= 1;
		band.firstId = id;
		band.top = y;
		band.height = rowHeights[row];
		band.lastCore = slots;
		for (int col = 0; col < slots; ++col, ++id)
		{
			const bool hall = id == bossRoom;
			const bool secretHost = id == leaf;
			const int width = hall ? 17 : secretHost && perimeter ? 6 :
				2 * rng->getInt(3, perimeter || spine ? 5 : (slots >= 5 ? 7 : 9));
			const int maxHeight = std::min(rowHeights[row], 7);
			const int height = hall ? 11 : secretHost ? 4 : rng->getInt(3, perimeter ? std::min(4, maxHeight) : maxHeight);
			const int offset = hall || secretHost || perimeter || spine ? 0 : rng->getInt(rowHeights[row] - height + 1);
			band.rooms.emplace_back(0, y + offset, width, height);
			if (secretHost && perimeter)
			{
				if (col == 0)
					band.firstCore = 1;
				else
					band.lastCore = slots - 1;
			}
			if (col + 1 < slots)
			{
				const bool shared = std::find(seams.begin(), seams.end(), id) != seams.end();
				if (shared)
					direct.emplace_back(id, id + 1);
				band.gaps.push_back(shared ? 1 : rng->getInt(6, perimeter ? 8 : 10));
			}
		}
		y += rowHeights[row] + (row + 1 < rows ? rowGaps[row] : 0);
	}

	const auto maximumSpan = [&](const Band& band)
	{
		int width = band.span(band.firstCore, band.lastCore);
		for (int i = band.firstCore; i < band.lastCore; ++i)
		{
			if (band.firstId + i != bossRoom)
				width += 18 - band.rooms[i].width;
			if (i + 1 < band.lastCore && band.gaps[i] != 1)
				width += maxBaseGap - band.gaps[i];
		}
		return width;
	};
	const auto stretch = [&](Band& band, int goal)
	{
		int extra = goal - band.span(band.firstCore, band.lastCore);
		while (extra >= 2)
		{
			bool changed = false;
			for (int i = band.firstCore; i < band.lastCore && extra >= 2; ++i)
				if (band.firstId + i != bossRoom && band.rooms[i].width <= 16)
				{
					band.rooms[i].width += 2;
					extra -= 2;
					changed = true;
				}
			if (!changed)
				break;
		}
		for (int i = band.firstCore; i + 1 < band.lastCore && extra > 0; ++i)
			if (band.gaps[i] != 1)
			{
				const int add = std::min(extra, maxBaseGap - band.gaps[i]);
				band.gaps[i] += add;
				extra -= add;
			}
	};

	std::vector<std::pair<int, int>> requiredLinks;
	for (int group = 0; group < 2; ++group)
	{
		auto& first = bands[group * rowsPerGuide];
		auto& last = bands[group * rowsPerGuide + 1];
		const int shape = group == 0 ? figure : secondary;
		const int direction = group == 0 ? bend : secondBend;
		const int center = xCenter + (group == 0 ? -groupShift : groupShift);
		const int height = last.top + last.height - first.top;
		const bool large = group != 0;
		if (shape <= 1)
		{
			std::vector<Room> chain = first.rooms;
			chain.insert(chain.end(), last.rooms.begin(), last.rooms.end());
			std::vector<int> gaps;
			int span = 0;
			for (int i = 0; i < static_cast<int>(chain.size()); ++i)
			{
				span += chain[i].width;
				if (i + 1 == static_cast<int>(chain.size()))
					continue;
				const int roomId = first.firstId + i;
				const bool shared = std::find(seams.begin(), seams.end(), roomId) != seams.end();
				const int gap = shared ? 1 : rng->getInt(large ? 8 : 6, large ? 11 : 8);
				gaps.push_back(gap);
				span += gap;
				if (shared && i + 1 == static_cast<int>(first.rooms.size()))
					direct.emplace_back(roomId, roomId + 1);
			}
			const int guideWidth = std::min(span, large ? 86 : 56);
			const Room frame(center - guideWidth / 2, first.top, guideWidth, height);
			map->generationFrames.push_back(frame);
			int x = center - span / 2;
			for (int i = 0; i < static_cast<int>(chain.size()); ++i)
			{
				auto room = chain[i];
				const int roomId = first.firstId + i;
				const bool isLeaf = roomId == leaf;
				const bool isBoss = roomId == bossRoom;
				if (!isBoss && !isLeaf)
					room.height = rng->getInt(5, 6);
				room.left = x;
				const float offset = (x - frame.left + room.width / 2.f) / frame.width;
				const int towardCenter = large ? -1 : 1;
				const bool offGuide = offset < 0.f || offset > 1.f;
				const int irregularity = offGuide ? rng->getInt(3, 6) * (rng->getBool() ? 1 : -1)
					: rng->getBool(0.35) ? rng->getInt(-4, 4) : 0;
				int top = frame.top + static_cast<int>(std::round(height * spineHeight(shape, std::clamp(offset, 0.f, 1.f), direction)))
					- room.height / 2 + irregularity;
				if (i == static_cast<int>(chain.size()) / 2)
					top += towardCenter * 3;
				room.top = isBoss ? frame.top + height - room.height : std::clamp(top, frame.top, frame.top + height - room.height);
				map->rooms.push_back(room);
				x += room.width + (i < static_cast<int>(gaps.size()) ? gaps[i] : 0);
			}
			map->generationBands.push_back({frame.left, first.top, frame.width, first.height});
			map->generationBands.push_back({frame.left, last.top, frame.width, last.height});
			continue;
		}

		if (shape == 2)
		{
			const int total = static_cast<int>(first.rooms.size() + last.rooms.size());
			const int step = large ? 18 : 15;
			const Room frame(center - 3 * step / 2, first.top, 3 * step, height);
			map->generationFrames.push_back(frame);
			const auto begin = map->rooms.size();

			for (int i = 0; i < 4; ++i)
			{
				const bool hall = first.firstId + i == bossRoom;
				const bool secretHost = first.firstId + i == leaf;
				const auto vertex = zigVertex(i, direction);
				const int wide = hall ? 17 : rng->getInt(11, 14);
				const int tall = hall ? 11 : secretHost ? 4 : rng->getInt(5, 6);
				const int x = frame.left + i * step - wide / 2;
				const int y = frame.top + static_cast<int>(std::round(vertex.y * frame.height)) - tall / 2;
				map->rooms.emplace_back(x, std::clamp(y, frame.top, frame.top + frame.height - tall), wide, tall);
				if (i != 0)
					requiredLinks.emplace_back(first.firstId + i - 1, first.firstId + i);
			}

			// Extra rooms grow from the sides of the zigzag, leaving its four vertices in place.
			for (int i = 4; i < total; ++i)
			{
				const int wide = rng->getInt(7, 11);
				const int tall = rng->getInt(4, 6);
				std::vector<Room> places;
				for (int node = 0; node < i; ++node)
				{
					if (first.firstId + node == leaf)
						continue;
					const auto& anchor = map->rooms[begin + node];
					const int gap = rng->getInt(6, 9);
					for (int side : {-1, 1})
					{
						const int x = side < 0 ? anchor.left - gap - wide : anchor.left + anchor.width + gap;
						const int y = std::clamp(anchor.top + rng->getInt(-4, 4),
							frame.top - (large ? 0 : 3), frame.top + frame.height - tall + (large ? 3 : 0));
						const Room room(x, y, wide, tall);
						if (bounds.contains(room.left, room.top)
							&& bounds.contains(room.left + room.width - 1, room.top + room.height - 1)
							&& std::none_of(map->rooms.begin(), map->rooms.end(), [&](const Room& other)
							{
								return roomGap(room, other) < minRoomGap;
							}))
							places.push_back(room);
					}
				}
				if (places.empty())
					return false;
				map->rooms.push_back(rng->getOne(places));
			}
			map->generationBands.push_back({frame.left, first.top, frame.width, first.height});
			map->generationBands.push_back({frame.left, last.top, frame.width, last.height});
			continue;
		}

		if (shape == 4)
		{
			const int total = static_cast<int>(first.rooms.size() + last.rooms.size());
			const int midY = first.top + height / 2;
			const int span = large ? 48 : 36;
			const Room frame(center - span / 2, first.top, span, height);
			map->generationFrames.push_back(frame);
			std::vector<Room> cluster;
			cluster.reserve(total);
			const std::array<Point, 5> preferred{{
				{-1, -1}, {1, -1}, {0, 0}, {-1, 1}, {1, 1},
			}};
			constexpr int centerWidth = 10;
			for (int i = 0; i < 5; ++i)
			{
				const bool hall = first.firstId + i == bossRoom;
				const int wide = i == 2 ? centerWidth : hall ? 17 : 8;
				const int tall = i == 2 ? 7 : hall ? 11 : 4;
				const auto arm = preferred[i];
				const int gap = rng->getInt(large ? 7 : 5, large ? 9 : 6);
				const int x = arm.x == 0 ? center - wide / 2
					: arm.x < 0 ? center - centerWidth / 2 - gap - wide : center + centerWidth / 2 + gap;
				const int y = i == 2 ? midY - tall / 2
					: hall ? frame.top + height - tall
					: arm.y < 0 ? first.top : last.top + last.height - tall;
				cluster.emplace_back(x, y, wide, tall);
			}

			// The four anchor rooms use the crossing as their common hub.
			requiredLinks.emplace_back(first.firstId, first.firstId + 2);
			requiredLinks.emplace_back(first.firstId + 1, first.firstId + 2);
			requiredLinks.emplace_back(first.firstId + 2, first.firstId + 3);
			requiredLinks.emplace_back(first.firstId + 2, first.firstId + 4);
			std::vector<int> arms{1, 3, 4};
			if (first.firstId != leaf)
				arms.push_back(0);
			rng->shuffle(arms);
			for (int i = 5; i < total; ++i)
			{
				const int arm = arms[(i - 5) % arms.size()];
				const int side = preferred[arm].x;
				const auto& anchor = cluster[arm];
				const int wide = 2 * rng->getInt(3, 5);
				const int repeated = (i - 5) / static_cast<int>(arms.size());
				const int gap = 7 + repeated * 15 + rng->getInt(3);
				const int x = side < 0 ? anchor.left - gap - wide : anchor.left + anchor.width + gap;
				const int y = std::clamp(anchor.top + rng->getInt(-4, 4), frame.top - (large ? 0 : 3),
					frame.top + height - 4 + (large ? 3 : 0));
				cluster.emplace_back(x, y, wide, 4);
			}
			map->rooms.insert(map->rooms.end(), cluster.begin(), cluster.end());
			map->generationBands.push_back({frame.left, first.top, frame.width, first.height});
			map->generationBands.push_back({frame.left, last.top, frame.width, last.height});
			continue;
		}
		// Leave room for branches outside the closed figure as well as on its perimeter.
		for (auto* band : {&first, &last})
		{
			const int end = band->lastCore - 1;
			const int endId = band->firstId + end;
			if (band->firstCore == 0 && end + 1 == static_cast<int>(band->rooms.size()) && end >= 2
				&& endId != bossRoom && endId != leaf && band->gaps[end - 1] != 1 && rng->getBool(0.65))
				--band->lastCore;
		}

		const int minSpan = std::max(first.span(first.firstCore, first.lastCore), last.span(last.firstCore, last.lastCore));
		int span = minSpan + 16;
		if (perimeterGroups[group])
		{
			const int maxSpan = std::min(maximumSpan(first), maximumSpan(last));
			if (minSpan > maxSpan)
				return false;
			span = std::clamp(large ? (shape == 5 ? 66 : 60) : (shape == 5 ? 44 : 39), minSpan, maxSpan);
			stretch(first, span);
			stretch(last, span);
			for (const auto* band : {&first, &last})
				for (int i = band->firstCore; i + 1 < band->lastCore; ++i)
					requiredLinks.emplace_back(band->firstId + i, band->firstId + i + 1);
			requiredLinks.emplace_back(first.firstId + first.firstCore, last.firstId + last.firstCore);
			requiredLinks.emplace_back(first.firstId + first.lastCore - 1, last.firstId + last.lastCore - 1);
		}
		const Room frame(center - span / 2, first.top, span, height);
		map->generationFrames.push_back(frame);
		for (int row = group * rowsPerGuide; row < (group + 1) * rowsPerGuide; ++row)
		{
			auto& band = bands[row];
			const bool upperBand = row % rowsPerGuide == 0;
			const int coreWidth = band.span(band.firstCore, band.lastCore);
			const float middle = (band.top - frame.top + band.height / 2.f) / frame.height;
			const int guideShift = static_cast<int>(std::round(direction * frame.width * guideAxis(shape, middle)));
			const int coreOrigin = center - coreWidth / 2 + guideShift;
			int x = coreOrigin;
			if (band.firstCore > 0)
				x -= band.rooms.front().width + band.gaps.front();
			const int origin = x;
			for (std::size_t col = 0; col < band.rooms.size(); ++col)
			{
				auto room = band.rooms[col];
				room.left = x;
				if (shape == 5 && band.firstId + static_cast<int>(col) != bossRoom
					&& band.firstId + static_cast<int>(col) != leaf)
				{
					const float normalized = std::clamp((room.left + room.width / 2.f - center) / (span / 2.f), -1.f, 1.f);
					const int curve = static_cast<int>(std::round(frame.height / 2.f * (1.f - std::sqrt(1.f - normalized * normalized))));
					room.top += upperBand ? std::min(curve, band.height - room.height) : -std::min(curve, 1);
				}
				const bool offGuide = static_cast<int>(col) >= band.lastCore || static_cast<int>(col) < band.firstCore;
				if (offGuide && band.firstId + static_cast<int>(col) != leaf)
					room.top += (upperBand ? -1 : 1) * rng->getInt(2, 4);
				if (!offGuide && col > 0 && col + 1 < band.rooms.size() && rng->getInt(4) == 0
					&& band.firstId + static_cast<int>(col) != bossRoom)
					room.top = std::clamp(room.top + rng->getInt(-2, 2), band.top, band.top + band.height - room.height);
				map->rooms.push_back(room);
				x += room.width + (col < band.gaps.size() ? band.gaps[col] : 0);
			}
			map->generationBands.emplace_back(origin, band.top, x - origin, band.height);
		}
	}

	const auto frameArea = [](const Room& frame) { return frame.width * frame.height; };
	if (frameArea(map->generationFrames[1]) * 5 < frameArea(map->generationFrames[0]) * 6)
		return false;

	auto rooms = std::span(map->rooms);
	auto outlines = std::span(map->generationBands);
	const int inward = rng->getInt(0, 5);
	auto& baseFrame = map->generationFrames[0];
	auto& largeFrame = map->generationFrames[1];
	constexpr float firstGrowth = 1.6f;
	constexpr float squareGrowth = 1.5f;
	const float baseFactor = firstGrowth * (figure == 3 ? squareGrowth : 1.f);
	const float largeFactor = secondary == 3 ? squareGrowth : 1.f;
	enlargeFigure(baseFrame, rooms.first(boundary), outlines.first(rowsPerGuide),
		static_cast<int>(std::ceil(frameArea(baseFrame) * baseFactor)), true, inward);
	enlargeFigure(largeFrame, rooms.subspan(boundary), outlines.subspan(rowsPerGuide),
		std::max(static_cast<int>(std::ceil(frameArea(largeFrame) * largeFactor)),
			(frameArea(baseFrame) * 6 + 4) / 5), false, inward);

	if (turnedGuide != 0)
	{
		const bool first = turnedGuide == 1;
		auto& frame = first ? baseFrame : largeFrame;
		// Rotate in screen space, where cells are twice as tall as they are wide.
		const int width = frame.height * 2;
		const int height = (frame.width + 1) / 2;
		if (width > bounds.width || height > bounds.height)
			return false;
		const Room turned(
			std::clamp(frame.left + (frame.width - width) / 2, bounds.left, bounds.left + bounds.width - width),
			std::clamp(frame.top + (frame.height - height) / 2, bounds.top, bounds.top + bounds.height - height),
			width, height);
		const auto rotate = [&](float x, float y)
		{
			return sf::Vector2f(turned.left + (1.f - (y - frame.top) / frame.height) * turned.width,
				turned.top + (x - frame.left) / frame.width * turned.height);
		};
		auto turnedRooms = first ? rooms.first(boundary) : rooms.subspan(boundary);
		auto otherRooms = first ? rooms.subspan(boundary) : rooms.first(boundary);
		auto turnedBands = first ? outlines.first(rowsPerGuide) : outlines.subspan(rowsPerGuide);
		auto otherBands = first ? outlines.subspan(rowsPerGuide) : outlines.first(rowsPerGuide);
		auto& otherFrame = first ? largeFrame : baseFrame;
		for (auto& room : turnedRooms)
		{
			const auto center = rotate(room.left + room.width / 2.f, room.top + room.height / 2.f);
			const int roomHeight = (room.width + 1) / 2;
			room.width = room.height * 2;
			room.height = roomHeight;
			room.left = static_cast<int>(std::round(center.x - room.width / 2.f));
			room.top = static_cast<int>(std::round(center.y - room.height / 2.f));
		}
		for (auto& band : turnedBands)
		{
			const auto a = rotate(static_cast<float>(band.left), static_cast<float>(band.top + band.height));
			const auto b = rotate(static_cast<float>(band.left + band.width), static_cast<float>(band.top));
			const int left = static_cast<int>(std::round(a.x));
			const int top = static_cast<int>(std::round(a.y));
			band = {left, top, static_cast<int>(std::round(b.x)) - left, static_cast<int>(std::round(b.y)) - top};
		}
		frame = turned;

		// Put the guides side by side so the tall guide has room without crossing the other rooms.
		const auto footprint = [](Room guide, std::span<Room> group)
		{
			int left = guide.left, right = guide.left + guide.width;
			for (const auto& room : group)
			{
				left = std::min(left, room.left);
				right = std::max(right, room.left + room.width);
			}
			return std::pair(left, right);
		};
		const auto [turnedLeft, turnedRight] = footprint(frame, turnedRooms);
		const auto [otherLeft, otherRight] = footprint(otherFrame, otherRooms);
		const int gap = 4;
		const int totalWidth = turnedRight - turnedLeft + otherRight - otherLeft + gap;
		if (totalWidth > available.width)
			return false;
		const int leftEdge = available.left + (available.width - totalWidth) / 2;
		const int turnedOffset = first ? leftEdge - turnedLeft : leftEdge + otherRight - otherLeft + gap - turnedLeft;
		const int otherOffset = first ? leftEdge + turnedRight - turnedLeft + gap - otherLeft : leftEdge - otherLeft;
		const auto shift = [](Room& guide, std::span<Room> group, std::span<Room> bands, int offset)
		{
			guide.left += offset;
			for (auto& room : group)
				room.left += offset;
			for (auto& band : bands)
				band.left += offset;
		};
		shift(frame, turnedRooms, turnedBands, turnedOffset);
		shift(otherFrame, otherRooms, otherBands, otherOffset);
	}

	const auto insideMap = [&](const Room& rect)
	{
		return map->isInBounds({rect.left, rect.top})
			&& map->isInBounds({rect.left + rect.width - 1, rect.top + rect.height - 1});
	};
	if (!insideMap(baseFrame) || !insideMap(largeFrame)
		|| !std::all_of(outlines.begin(), outlines.end(), insideMap))
		return false;

	for (const auto& [leftId, rightId] : direct)
	{
		auto& left = rooms[leftId];
		auto& right = rooms[rightId];
		if (turnedGuide != 0 && (leftId < boundary ? 1 : 2) == turnedGuide)
		{
			const int extraGap = right.top - left.top - left.height - 1;
			left.top += extraGap / 2;
			right.top -= extraGap - extraGap / 2;
		}
		else
		{
			const int extraGap = right.left - left.left - left.width - 1;
			left.left += extraGap / 2;
			right.left -= extraGap - extraGap / 2;
		}
	}

	const int corridorLimit = linkedCorridors ? 18 : (compactCorridors ? 20 : maxCorridor);
	if (!buildGraph(*map, *rng, map->rooms, direct, leaf, leafNeighbor, bounds, requiredLinks, corridorLimit, corridorFeatures))
		return false;

	if (corridorFeatures)
	{
		addCorridorFeature(*map, *rng, bounds, false);
		if (rng->getInt(8) == 0)
			addCorridorFeature(*map, *rng, bounds, true);
	}

	entryRoom = rng->getInt(guide.rooms.front());
	if (entryRoom == leaf)
		entryRoom = leafNeighbor;
	if (milestone)
	{
		const auto& room = map->rooms[leaf];
		const int direction = leaf == 0 ? -1 : 1;
		const int wallX = direction < 0 ? room.left - 1 : room.left + room.width;
		if (!placeStairPassage(map->rooms[bossRoom])
			|| !map->placeSecretRoom({wallX, room.top + room.height / 2}, {direction, 0}))
			return false;
	}
	if (linkedCorridors)
		joinCorridors(*map, *rng, bounds);
	map->generationGuide = figure * 2 + (bend < 0);
	map->secondaryGuide = secondary * 2 + (secondBend < 0);
	map->guideStyle = 2;
	map->turnedGuide = turnedGuide;
	removeWalls();
	return true;
}

bool Dungeon::placeStairPassage(const Room& room)
{
	const int x = room.left + room.width / 2;
	const int top = room.top + room.height;
	constexpr int length = 3;
	for (int y = top; y <= top + length; ++y)
		for (int column = x - 1; column <= x + 1; ++column)
		{
			if (!map->isInBounds(column, y) || map->at(column, y).type != Tile::Wall)
				return false;
		}
	carveRoom({x, top, 1, length}, Tile::Corridor);
	map->at(x, top).type = Tile::Door;
	map->setDownStairs({x, top + length - 1});
	return true;
}

void Dungeon::onGenerate()
{
	const bool milestone = depth % 5 == 0;
	const auto compatible = [&](int first, int second)
	{
		return first != second && (legacyLayout || first >= 2 || second >= 2 || first < 0);
	};
	const auto chooseGuide = [&](int excluded)
	{
		std::vector<int> choices;
		for (int i = 0; i < figureCount; ++i)
			if (compatible(excluded, i))
				choices.insert(choices.end(), i < 2 ? 1 : 3, i);
		return static_cast<int>(rng->getOne(choices));
	};
	const int figure = chooseGuide(-1);
	const int secondary = chooseGuide(figure);
	const int roomCount = (legacyLayout ? rng->getInt(10, 16) : rng->getInt(12, 17)) - (milestone ? 1 : 0);
	const auto tryPair = [&](int first, int second)
	{
		if (milestone && roomCount == 9 && second == 4 && (first == 3 || first == 5))
			std::swap(first, second);
		auto orientationRng = *rng;
		const int turnedGuide = rotateGuides ? orientationRng.getInt(0, 2) : 0;
		const auto originalRng = *rng;
		const int rotationAttempts = turnedGuide != 0 ? 24 : 0;
		for (int attempt = 0; attempt < maxAttempts + rotationAttempts; ++attempt)
		{
			if (turnedGuide != 0 && attempt == rotationAttempts)
				*rng = originalRng;
			if (generateLayout(milestone, first, second, roomCount, attempt < rotationAttempts ? turnedGuide : 0))
				return true;
		}
		return false;
	};

	bool ready = tryPair(figure, secondary);
	if (!ready)
	{
		// Prefer the original second figure, but let a crowded layout try other shapes.
		std::vector<int> alternatives;
		for (int i = 0; i < figureCount; ++i)
			if (compatible(figure, i) && i != secondary)
				alternatives.push_back(i);
		rng->shuffle(alternatives);
		ready = std::any_of(alternatives.begin(), alternatives.end(),
			[&](int alternative) { return tryPair(figure, alternative); });
	}
	if (!ready)
		throw std::runtime_error("Dungeon layout could not satisfy the room and corridor rules.");

	// Keep the placement system's first-room protection for a new hero.
	std::swap(map->rooms.front(), map->rooms[entryRoom]);
	const auto& entrance = map->rooms.front();
	const auto up = findFloor(entrance);
	map->setUpStairs(up);

	if (!milestone)
	{
		const auto& exit = *std::max_element(map->rooms.begin() + 1, map->rooms.end(), [&](const Room& a, const Room& b)
		{
			return distanceToRoom(up, a) < distanceToRoom(up, b);
		});
		map->setDownStairs(findFloor(exit));
	}

	for (std::size_t i = 0; i < map->rooms.size(); ++i)
	{
		const auto& room = map->rooms[i];
		const int gold = rng->getBool() ? rng->getInt(50 + 10 * depth) + 2 : 0;
		if (gold > 0)
		{
			auto reward = Item::createGold(gold);
			reward->setPosition(findFloor(room));
			map->attach(std::move(reward));
		}
		if ((depth != 1 || i != 0) && rng->getInt(100) < (gold > 0 ? 80 : 25))
		{
			auto monster = Actor::createMonster(*rng, depth, false);
			monster->setPosition(findFloor(room));
			map->attach(std::move(monster));
		}
	}

	++noFood;
	placeItems();
	placeTraps();
	placeHarmlessSnake();

	if (depth == 1)
		map->at(up).type = Tile::Floor;
}


sf::Vector2i Dungeon::findFloor(const Room& room)
{
	sf::Vector2i pos;

	do
	{
		pos.x = room.left + rng->getInt(room.width);
		pos.y = room.top + rng->getInt(room.height);
	
	} while (map->at(pos).type != Tile::Floor && map->at(pos).type != Tile::Corridor);

	return pos;
}

void Dungeon::addTreasures(const Room& room)
{
	/* new_level.c */
	// treas_room: Add a treasure room

	const int minTreasures = 2;
	const int maxTreasures = 8;

	int spots = (room.width - 2) * (room.height - 2) - minTreasures;

	if (spots > maxTreasures - minTreasures)
		spots = maxTreasures - minTreasures;

	int numItems = rng->getInt(spots) + minTreasures;

	for (int i = 0; i < numItems; ++i)
	{
		sf::Vector2i pos;

		do
			pos = findFloor(room);
		while (map->itemAt(pos));

		auto item = Item::createItem(*rng, noFood);
		item->setPosition(pos);
		map->attach(std::move(item));
	}

	int numMonsters = rng->getInt(spots) + minTreasures;

	if (numMonsters < numItems + 2)
		numMonsters = numItems + 2;

	spots = (room.width - 2) * (room.height - 2);

	if (numMonsters > spots)
		numMonsters = spots;

	// Fill up room with monsters from the next level down
	for (int i = 0; i < numMonsters; ++i)
	{
		// spots = 0; // ?

		sf::Vector2i pos;

		do
			pos = findFloor(room);
		while (map->actorAt(pos));

		auto monster = Actor::createMonster(*rng, depth + 1, false);
		monster->setPosition(pos);
		monster->addFlag(Actor::IsMean);
		map->attach(std::move(monster));
	}
}

void Dungeon::placeHarmlessSnake()
{
	// Use a copy so the variant does not change later seeded generation.
	auto variantRng = *rng;
	if (variantRng.getInt(20) != 0)
		return;

	std::vector<Actor*> candidates;
	for (const auto& actor : map->actors)
	{
		if (actor->getChar() != L'S')
			continue;
		const auto room = map->roomAt(actor->getPosition());
		if (room.width == 0 || room.contains(map->upStairs) || room.contains(map->downStairs))
			continue;

		int exits = 0;
		const auto countDoor = [&](int x, int y)
		{
			if (map->isInBounds(x, y) && map->at(x, y).type == Tile::Door)
				++exits;
		};
		for (int x = room.left; x < room.left + room.width; ++x)
		{
			countDoor(x, room.top - 1);
			countDoor(x, room.top + room.height);
		}
		for (int y = room.top; y < room.top + room.height; ++y)
		{
			countDoor(room.left - 1, y);
			countDoor(room.left + room.width, y);
		}
		if (exits == 1 && std::none_of(map->actors.begin(), map->actors.end(), [&](const auto& other)
			{ return other != actor && room.contains(other->getPosition()); }))
			candidates.push_back(actor.get());
	}
	if (!candidates.empty())
		variantRng.getOne(candidates)->makeHarmlessSnake();
}

void Dungeon::placeItems()
{
	const int TreasureRoom = 15; // TREAS_ROOM 20 > 15
	const int MaxItems = 10; // MAXOBJ 9 > 10

	const int firstTreasureRoom = depth == 1 ? 1 : 0;
	const int eligibleRooms = static_cast<int>(map->rooms.size()) - firstTreasureRoom;
	if (eligibleRooms > 0 && rng->getInt(TreasureRoom) == 0)
		addTreasures(map->rooms[firstTreasureRoom + rng->getInt(eligibleRooms)]);

	for (int i = 0; i < MaxItems; ++i)
	{
		if (rng->getInt(100) < 36)
		{
			sf::Vector2i pos;

			do
			{
				const auto& room = rng->getOne(map->rooms);
				pos = findFloor(room);

			} while (map->itemAt(pos));

			auto item = Item::createItem(*rng, noFood);
			item->setPosition(pos);
			map->attach(std::move(item));
		}
	}
}

void Dungeon::placeTraps()
{
	const int MaxTraps = 10;
	const int firstTrapRoom = depth == 1 ? 1 : 0;
	const int eligibleRooms = static_cast<int>(map->rooms.size()) - firstTrapRoom;

	if (eligibleRooms > 0 && rng->getInt(10) < depth)
	{
		// int numTraps = rng->getInt(depth / 4) + 1;
		int numTraps = 1;

		if (depth >= 4)
			numTraps += rng->getInt(depth / 4);

		if (numTraps > MaxTraps)
			numTraps = MaxTraps;

		for (int i = 0; i < numTraps; ++i)
		{
			sf::Vector2i pos;

			do
			{
				const auto& room = map->rooms[firstTrapRoom + rng->getInt(eligibleRooms)];
				pos = findFloor(room);

			} while (map->trapAt(pos));

			auto type = static_cast<Trap::Type>(rng->getInt(Trap::TrapCount));
			auto trap = std::make_unique<Trap>(type);
			trap->setPosition(pos);
			map->attach(std::move(trap));
		}
	}
}
