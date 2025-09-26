#include "animation_system.h"

void AnimationSystem::update(std::vector<Entity>& entities, std::uint64_t frame) const
{
    for (auto& e : entities)
    {
        if (e.isDisabled())
        {
            continue;
        }

        const int frameRowCount = e.getFrameRowCount();
        const int frameColumnCount = e.getFrameColumnCount();
        const int animationDelay = e.getAnimationDelay();

        if (frameColumnCount <= 0 || animationDelay <= 0 || frame % animationDelay != 0)
        {
            continue;
        }

        int currentFrameColumn = e.getCurrentFrameColumn();
        int currentFrameRow = e.getCurrentFrameRow();

        if (currentFrameColumn + 1 >= frameColumnCount)
        {
            currentFrameColumn = 0;
            currentFrameRow++;
            if (currentFrameRow >= frameRowCount)
            {
                currentFrameRow = 0;
            }
        }
        else
        {
            currentFrameColumn++;
        }

        e.setCurrentFrameColumn(currentFrameColumn);
        e.setCurrentFrameRow(currentFrameRow);
    }
}

