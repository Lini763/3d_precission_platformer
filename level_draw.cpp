#include "level.h"

void DrawLevel(const Level& level, const Model& cubeModel) {
    (void)cubeModel;

    for (const MergedBox& box : level.mergedWires) {
        DrawCubeV(box.center, box.size, box.color);
        DrawCubeWiresV(box.center, box.size, GRAY);
    }

    for (const MergedCylinder& cyl : level.mergedCylinders) {
        DrawCylinderEx(cyl.start, cyl.end, cyl.radiusBottom, cyl.radiusTop, 16, cyl.color);
        DrawCylinderWiresEx(cyl.start, cyl.end, cyl.radiusBottom, cyl.radiusTop, 16, GRAY);
    }
}