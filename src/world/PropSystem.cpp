#include "World.h"

namespace TheWarden {

void World::addFurniture(Room& room) {
    const float cx = (room.bounds.min.x + room.bounds.max.x) * 0.5f;
    const float cz = (room.bounds.min.z + room.bounds.max.z) * 0.5f;
    auto add = [&](const char* mesh, float x, float z, const vec3& fallbackScale) {
        Prop prop;
        prop.meshType = mesh;
        prop.pos = {x, room.bounds.min.y, z};
        prop.scale = fallbackScale;
        prop.color = {0.72f, 0.68f, 0.58f, 1.0f};
        room.props.push_back(prop);
    };

    switch (room.type) {
    case RoomType::CLASSROOM:
        add("desk_set", cx - 2.0f, cz, {1.0f, 0.9f, 1.0f});
        add("desk_set", cx + 2.0f, cz, {1.0f, 0.9f, 1.0f});
        {
            Prop board;
            board.meshType = "blackboard";
            board.pos = {cx, room.bounds.min.y + 2.1f, room.bounds.max.z - 0.3f};
            board.scale = {1, 1, 1};
            board.color = {0.72f, 0.72f, 0.68f, 1};
            room.props.push_back(board);
            for (float x : {cx - 4.0f, cx + 4.0f}) {
                Prop window;
                window.meshType = "window_pane";
                window.pos = {x, room.bounds.min.y + 2.4f, room.bounds.max.z - 0.2f};
                window.scale = {1, 1, 1};
                window.color = {0.7f, 0.82f, 0.9f, 0.8f};
                room.props.push_back(window);
            }
        }
        break;
    case RoomType::OFFICE:
        add("teacher_desk", cx, cz, {1.6f, 0.8f, 0.8f});
        add("shelf", room.bounds.min.x + 1.0f, room.bounds.max.z - 1.0f, {0.8f, 1.6f, 0.4f});
        break;
    case RoomType::STORAGE:
        add("shelf", cx - 2.0f, cz, {0.8f, 1.6f, 0.4f});
        add("crate", cx + 1.5f, cz + 1.0f, {0.8f, 0.8f, 0.8f});
        break;
    case RoomType::BATHROOM:
        add("toilet", cx - 1.5f, cz, {0.7f, 0.8f, 0.7f});
        add("sink", cx + 1.5f, cz, {0.8f, 0.8f, 0.6f});
        break;
    case RoomType::CELL:
        add("bed", cx, cz, {0.9f, 0.9f, 0.9f});
        break;
    case RoomType::MAIN_HALL:
        add("bench", cx - 4.0f, cz + 3.0f, {1.2f, 0.8f, 0.7f});
        add("terminal", cx + 4.0f, cz + 3.0f, {0.8f, 1.4f, 0.6f});
        {
            Prop lamp;
            lamp.meshType = "lamp";
            lamp.pos = {cx, room.bounds.max.y - 0.1f, cz};
            lamp.scale = {1, 1, 1};
            lamp.color = {1.0f, 0.88f, 0.65f, 1};
            room.props.push_back(lamp);
        }
        break;
    case RoomType::PUZZLE_ROOM:
    case RoomType::COMM_ROOM:
        add("terminal", cx, cz, {0.8f, 1.4f, 0.6f});
        break;
    case RoomType::OUTDOOR:
        add("tree", room.bounds.min.x + 8.0f, cz, {1.0f, 1.0f, 1.0f});
        add("tree", room.bounds.max.x - 8.0f, cz + 8.0f, {0.8f, 0.8f, 0.8f});
        break;
    default:
        break;
    }
}

} // namespace TheWarden
