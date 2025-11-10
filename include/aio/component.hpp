#pragma once
#include <memory>
#include <vector>
#include <fstream>

namespace aio
{
    struct Component
    {
    public:
        /**
         * @brief Virtual destructor for the Component class.
         */
        virtual ~Component() = default;

        /**
         * @brief Initializes the component.
         */
        virtual void Initialize(std::ofstream& log) = 0;

        /**
         * @brief Shuts down the component.
         */
        virtual void Shutdown() = 0;

        /**
         * @brief Called on each tick.
         */
        virtual void OnTick() = 0;
    };

    struct ComponentManager
    {
    private:
        std::vector<std::shared_ptr<Component>> m_Components;

    public:
        static ComponentManager& GetInstance();

    public:
        inline size_t RegisterComponent(std::shared_ptr<Component> component)
        {
            if (component != nullptr)
            {
                m_Components.push_back(component);
                
                return m_Components.size() - 1;
            }

            return -1;
        }

        void InitializeComponents(std::ofstream& log)
        {
            for (const auto& component : m_Components)
            {
                if (component != nullptr)
                {
                    component->Initialize(log);
                }
            }
        }

        void ShutdownComponents()
        {
            for (const auto& component : m_Components)
            {
                if (component != nullptr)
                {
                    component->Shutdown();
                }
            }
        }

        void TickComponents()
        {
            for (const auto& component : m_Components)
            {
                if (component != nullptr)
                {
                    component->OnTick();
                }
            }
        }
    };
}