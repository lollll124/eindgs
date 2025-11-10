#include <aio/component.hpp>

namespace aio
{
    ComponentManager& ComponentManager::GetInstance()
    {
        static ComponentManager instance;
        return instance;
    }
}