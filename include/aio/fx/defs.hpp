#pragma once
#include <atomic>
#include <vector>
#include <string>
#include <map>
#include <memory>
#include <cstdint>
#include <functional>
#include <shared_mutex>

namespace fx
{
    template<typename... Args>
    class fwEvent
    {
    public:
        using TFunc = std::function<bool(Args...)>;

    public:
        struct callback
        {
            TFunc function;
            std::unique_ptr<callback> next = nullptr;
            int order = 0;
            size_t cookie = -1;

            callback(TFunc func)
                : function(func)
            {

            }

            ~callback()
            {
                while (next)
                {
                    next = std::move(next->next);
                }
            }
        };

        std::unique_ptr<callback> m_callbacks;
        std::atomic<size_t> m_connectCookie = 0;
    };
    class fwRefCountable
    {
    private:
        class RefCount
        {
        private:
            std::atomic<uint32_t> m_count;
        
        public:
            RefCount()
                : m_count(0)
            {

            }

            inline std::atomic<uint32_t>& GetCount()
            {
                return m_count;
            }
        };

        RefCount m_refCount;

    public:
        inline uint32_t GetRefCount()
        {
            return m_refCount.GetCount();
        }

        virtual ~fwRefCountable() = default;

        virtual void AddRef() {};

        virtual bool Release() { return false; };
    };

    template<typename THolder>
    class IAttached
    {
    public:
        virtual void AttachToObject(THolder* object) {};
    };

    struct IgnoreCaseLess
    {
        using is_transparent = int; // Enables heterogeneous lookups in C++14 and later

        template<class T, class U>
        inline auto operator()(T&& lhs, U&& rhs) const
            -> decltype(std::forward<T>(lhs) < std::forward<U>(rhs)) // Return type deduction
        {
            // Get iterators for the beginning and end of both sequences
            auto it_lhs = std::begin(std::forward<T>(lhs));
            auto end_lhs = std::end(std::forward<T>(lhs));
            auto it_rhs = std::begin(std::forward<U>(rhs));
            auto end_rhs = std::end(std::forward<U>(rhs));

            // Iterate through both sequences character by character
            while (it_lhs != end_lhs && it_rhs != end_rhs)
            {
                // Convert characters to lowercase for comparison
                char char_lhs = std::tolower(*it_lhs);
                char char_rhs = std::tolower(*it_rhs);

                if (char_lhs < char_rhs)
                {
                    return true;
                }
                if (char_lhs > char_rhs)
                {
                    return false;
                }
                // If characters are equal (case-insensitively), continue to the next
                ++it_lhs;
                ++it_rhs;
            }

            // If one string is a prefix of the other, the shorter one comes first
            return (it_lhs == end_lhs) && (it_rhs != end_rhs);
        }
    };

    template<class T>
    class fwRefContainer
    {
    public:
        T* m_ref;

    public:
        fwRefContainer()
            : m_ref(nullptr)
        {

        }

        fwRefContainer(T* ref)
            : m_ref(ref)
        {
            if (m_ref)
            {
                m_ref->AddRef();
            }
        }

        ~fwRefContainer()
        {
            if (m_ref)
            {
                if (m_ref->Release())
                {
                    m_ref = nullptr;
                }
            }
        }

        fwRefContainer(const fwRefContainer& rc)
        {
            m_ref = rc.m_ref;

            if (m_ref)
            {
                m_ref->AddRef();
            }
        }

        template<typename TOther>
        fwRefContainer(const fwRefContainer<TOther>& rc)
        {
            m_ref = static_cast<T*>(rc.GetRef());

            if (m_ref)
            {
                m_ref->AddRef();
            }
        }

        uint32_t GetRefCount() const
        {
            return m_ref->GetRefCount();
        }

        T* GetRef() const
        {
            return m_ref;
        }

        T* operator->() const
        {
            return m_ref;
        }

        fwRefContainer& operator=(const fwRefContainer& other)
        {
            if (m_ref)
            {
                m_ref->Release();
            }

            m_ref = other.GetRef();

            if (m_ref)
            {
                m_ref->AddRef();
            }

            return *this;
        }

        template<class TOther>
        fwRefContainer& operator=(const fwRefContainer<TOther>& other)
        {
            if (m_ref)
            {
                m_ref->Release();
            }

            m_ref = other.GetRef();

            if (m_ref)
            {
                m_ref->AddRef();
            }

            return *this;
        }

        fwRefContainer& operator=(T* ref)
        {
            if (m_ref)
            {
                m_ref->Release();
            }

            m_ref = ref;

            if (m_ref)
            {
                m_ref->AddRef();
            }

            return *this;
        }
    };

    template<typename TContained>
    class InstanceRegistryBase : public fwRefCountable
    {
    public:
        static constexpr size_t kMaxSize = 128;

        std::vector<TContained> m_instances;

    public:
        InstanceRegistryBase()
            : m_instances(kMaxSize)
        {
        }

    public:
        const TContained& GetInstance(size_t key)
        {
            return m_instances[key];
        }

        void SetInstance(size_t key, const TContained& instance)
        {
            m_instances[key] = instance;
        }
    };

    using InstanceRegistry = InstanceRegistryBase<void*>;
    using RefInstanceRegistry = InstanceRegistryBase<fwRefContainer<fwRefCountable>>;

    template<class T>
	class Instance
	{
	private:
		static const char* ms_name;
		static T* ms_cachedInstance;

	public:
		static size_t ms_id;

	public:
		static T* Get(InstanceRegistry* registry)
		{
			T* instance = static_cast<T*>(registry->GetInstance(ms_id));

			assert(instance != nullptr);

			return instance;
		}

		static T* GetOptional(InstanceRegistry* registry)
		{
			return static_cast<T*>(registry->GetInstance(ms_id));
		}

		static const fwRefContainer<T>& Get(const fwRefContainer<RefInstanceRegistry>& registry)
		{
			// we're casting here to prevent invoking the fwRefContainer copy constructor
			// and ending up with a const reference to a temporary stack variable (as fwRefContainer<T> isn't fwRefContainer<fwRefCountable>).
			//
			// fwRefContainer of every type should have the exact same layout, and the instance registry will contain
			// instances of fwRefCountable, so any cast to a derived type *should* be safe.
			const fwRefContainer<T>& instance = *reinterpret_cast<const fwRefContainer<T>*>(&registry->GetInstance(ms_id));

			return instance;
		}

		static T* Get()
		{
			if (!ms_cachedInstance)
			{
				
			}

			return ms_cachedInstance;
		}

		static T* GetOptional()
		{
			if (!ms_cachedInstance)
			{
			}

			return ms_cachedInstance;
		}

		static void Set(T* instance)
		{
		}

		static void Set(T* instance, InstanceRegistry* registry)
		{
			registry->SetInstance(ms_id, instance);
		}

		static void Set(const fwRefContainer<T>& instance, fwRefContainer<RefInstanceRegistry> registry)
		{
			registry->SetInstance(ms_id, instance);
		}

		static const char* GetName()
		{
			return ms_name;
		}
	};

    
    template<typename THolder>
    class ComponentHolder
    {
    private:
        template<bool value, bool = true>
        struct AttachToImpl
        {
            template<typename TInstance>
            static void Run(TInstance* inst, THolder* holder)
            {

            }
        };

        template<bool dummy>
        struct AttachToImpl<true, dummy>
        {
            template<typename TInstance>
            static void Run(TInstance* inst, THolder* holder)
            {
                static_cast<IAttached<THolder>*>(inst)->AttachToObject(holder);
            }
        };

    public:
        //
        // Gets the object-specific instance registry.
        //
        virtual const fwRefContainer<RefInstanceRegistry>& GetInstanceRegistry() = 0;

        //
        // Utility function to get an instance of a particular interface from the instance registry.
        //
        template<typename TInstance>
        const fwRefContainer<TInstance>& GetComponent()
        {
            return Instance<TInstance>::Get(this->GetInstanceRegistry());
        }

        //
        // Utility function to set an instance of a particular interface in the instance registry.
        //
        template<typename TInstance>
        void SetComponent(fwRefContainer<TInstance> inst)
        {
            // attach to this resource if the component supports attaching
            AttachToImpl<std::is_base_of<IAttached<THolder>, TInstance>::value>::Run(inst.GetRef(), static_cast<THolder*>(this));

            Instance<TInstance>::Set(inst, this->GetInstanceRegistry());
        }

        //
        // Utility function to set a non-refcontainer (constructed?) instance of a particular interface in the instance registry.
        //
        template<typename TInstance>
        std::enable_if_t<std::is_base_of<fwRefCountable, TInstance>::value> SetComponent(TInstance*&& inst)
        {
            SetComponent(fwRefContainer<TInstance>(inst));
        }
    };
    
    template<typename TBase>
    class ComponentHolderImpl : public ComponentHolder<TBase>
    {
    public:
        struct RefInstanceRegistryHolder
        {
            fwRefContainer<RefInstanceRegistry> registry;

            RefInstanceRegistryHolder()
            {
                registry = new RefInstanceRegistry();
            }
        };

        RefInstanceRegistryHolder m_instanceRegistry;

    public:
        virtual const fwRefContainer<RefInstanceRegistry>& GetInstanceRegistry() override
        {
            return m_instanceRegistry.registry;
        }
    };

    class ResourceManager;
    enum class ResourceState
    {
        Uninitialized,
        Stopped,
        Starting,
        Started,
        Stopping
    };


    class Resource : public fwRefCountable, public ComponentHolderImpl<Resource>
    {
    public:
        //
        // Gets the resource name.
        //
        virtual const std::string& GetName() = 0;

        //
        // Gets the fully-qualified identifier of the resource.
        //
        virtual const std::string& GetIdentifier() = 0;

        //
        // Gets the root path of the resource in the application file system.
        //
        virtual const std::string& GetPath() = 0;

        //
        // Gets the current state of the resource.
        //
        virtual ResourceState GetState() = 0;

        //
        // Loads the resource from the specified root path - compatibility wrapper.
        //
        inline bool LoadFrom(const std::string& rootPath)
        {
            return LoadFrom(rootPath, nullptr);
        }

        //
        // Loads the resource from the specified root path.
        //
        virtual bool LoadFrom(const std::string& rootPath, std::string* errorResult) = 0;

        //
        // Starts the resource.
        //
        virtual bool Start() = 0;

        //
        // Stops the resource.
        //
        virtual bool Stop() = 0;

        //
        // Runs a top-level execution callback.
        //
        virtual void Run(std::function<void()>&& func) = 0;

        //
        // Gets a reference to the owning resource manager.
        //
        virtual ResourceManager* GetManager() = 0;

    public:
        //
        // An event to handle tasks to be performed after a resource is first loaded.
        //
        fwEvent<> OnLoad;

        //
        // An event to handle tasks to be performed before starting a resource.
        //
        fwEvent<> OnBeforeStart;

        //
        // An event to handle tasks to be performed before loading a Lua script.
        //
        fwEvent<std::vector<char>*> OnBeforeLoadScript;

        //
        // An event to handle tasks to be performed when starting a resource.
        //
        fwEvent<> OnStart;

        //
        // An event to handle tasks to be performed when stopping a resource.
        //
        fwEvent<> OnStop;

        //
        // An event invoked when the resource enters a top-level execution cycle.
        //
        fwEvent<> OnEnter;

        //
        // An event invoked when the resource leaves a top-level execution cycle.
        //
        fwEvent<> OnLeave;

        //
        // An event to handle tasks to be performed when a resource is created, after the game loads.
        //
        fwEvent<> OnCreate;

        //
        // An event to handle tasks to be performed when the resource becomes active.
        //
        fwEvent<> OnActivate;

        //
        // An event to handle tasks to be performed when the resource becomes inactive.
        //
        fwEvent<> OnDeactivate;

        //
        // An event to handle tasks to be performed before the resource gets deleted.
        //
        fwEvent<> OnRemove;
    };

    class ResourceManagerImpl;

    class ResourceImpl final : public Resource
	{
	public:
		std::string m_name;

		std::string m_rootPath;

		ResourceManagerImpl* m_manager;

		ResourceState m_state;

	public:
		ResourceImpl(const std::string& name, ResourceManagerImpl* manager);

		virtual bool LoadFrom(const std::string& rootPath, std::string* errorState) override;

		virtual const std::string& GetName() override;

		virtual const std::string& GetIdentifier() override;

		virtual const std::string& GetPath() override;

		virtual ResourceState GetState() override;

		virtual bool Start() override;

		virtual bool Stop() override;

		virtual void Run(std::function<void()>&& fn) override;

		virtual ResourceManager* GetManager() override;

	public:
		void Destroy();
	};

    class ResourceCacheEntryList : public fwRefCountable, public IAttached<Resource>
    {
    public:
        struct Entry
        {
            std::string resourceName;
            std::string basename;
            std::string remoteUrl;
            std::string referenceHash;
            unsigned __int64 size;
            std::map<std::string, std::string> extData;
        };

        Resource* m_parentResource;
        std::map<std::string, Entry, IgnoreCaseLess> m_entries;
        std::string m_initUrl;
    };

    struct INetLibrary
    {
        virtual unsigned __int16 GetServerNetId() = 0;
		virtual unsigned __int16 GetServerSlotId() = 0;
		virtual unsigned __int16 GetHostNetID() = 0;
		virtual unsigned int GetHostBase() = 0;
		virtual const char* GetPlayerName() = 0;
		virtual void SetPlayerName(const char* name) = 0;
		virtual void SetBase(unsigned int base) = 0;
		virtual void RunFrame() = 0;
		virtual void Disconnect(const char* reason) = 0;
		virtual bool DequeueRoutedPacket(char*, unsigned __int64*, unsigned __int16*) = 0;
		virtual void RoutePacket(const char*, unsigned __int64, unsigned __int16) = 0;
		virtual void SendReliableCommand(const char*, const char*, unsigned __int64) = 0;
    };

    struct in_addr
	{
		union
		{
			struct
			{
				unsigned __int8 s_b1;
				unsigned __int8 s_b2;
				unsigned __int8 s_b3;
				unsigned __int8 s_b4;
			} S_un_b;

			struct
			{
				unsigned __int16 s_w1;
				unsigned __int16 s_w2;
			} S_un_w;

			unsigned int S_addr;
		} S_un;
	};

	struct sockaddr_in
	{
		unsigned __int16 sin_family;
		unsigned __int16 sin_port;
		in_addr sin_addr;
		char sin_zero[8];
	};

	struct in6_addr
	{
		union
		{
			unsigned __int8 Byte[16];
			unsigned __int16 Word[8];
		} u;
	};

	struct SCOPE_ID
	{
		union
		{
			struct
			{
				unsigned __int32 Zone : 28;
				unsigned __int32 Scope : 4;
			} __s0;

			unsigned int Value;
		} __u0;
	};



	struct sockaddr_in6
	{
		unsigned __int16 sin6_family;
		unsigned __int16 sin6_port;
		unsigned int sin6_flowinfo;
		in6_addr sin6_addr;

		union
		{
			unsigned int sin6_scope_id;
			SCOPE_ID sin6_scope_struct;
		} __u4;
	};

	struct NetAddress
	{
		enum NetAddressType : __int32
		{
			NA_NONE  = 0x0,
			NA_INET4 = 0x1,
			NA_INET6 = 0x2,
		};

		NetAddressType type;

		union
		{
			sockaddr_in m_in4;
			sockaddr_in6 m_in6;
		};
	};

	struct INetMetricSink : public fwRefCountable
	{
		virtual void OnIncomingPacket(const void*) = 0;
		virtual void OnOutgoingPacket(const void*) = 0;
		virtual void OnIncomingRoutePackets(int) = 0;
		virtual void OnOutgoingRoutePackets(int) = 0;
		virtual void OnPingResult(int) = 0;
		virtual void OnRouteDelayResult(int) = 0;
		virtual void OnPacketLossResult(int) = 0;
		virtual void OnIncomingCommand(unsigned int, unsigned __int64, bool) = 0;
		virtual void OnOutgoingCommand(unsigned int, unsigned __int64, bool) = 0;
		virtual void OverrideBandwithStatus(unsigned int, unsigned int) = 0;
	};

	struct __declspec(align(8)) RoutingPacket
	{
		unsigned __int64 netID;
		std::string payload;
		unsigned int genTime;
	};

	struct sockaddr_storage
	{
		unsigned __int16 ss_family; // Address family
		char __ss_pad1[6];
		__int64 __ss_align; // Alignment padding
		char __ss_pad2[112]; // Padding to make the structure large enough
	};

	struct PeerAddress
	{
		union AddressData
		{
			sockaddr_storage addr;
			sockaddr_in addr4;
			sockaddr_in6 addr6;
		};

		AddressData m_addr;
	};

    struct INetLibraryInherit
	{
		virtual NetAddress* GetCurrentServer(NetAddress* result) = 0;
		virtual void ProcessOOB(const NetAddress*, const char*, unsigned __int64) = 0;
		virtual int GetConnectionState() = 0;
		virtual void SetConnectionState(int state) = 0;
		virtual int GetServerProtocol() = 0;
		virtual INetMetricSink* GetMetricSink() = 0;
		virtual void HandleReliableCommand(unsigned int, const char*, unsigned __int64) = 0;
		virtual void HandleConnected(int, int, int, int, unsigned __int64) = 0;
		virtual void EnqueueRoutedPacket(unsigned __int16, const std::string*) = 0;
		virtual bool GetOutgoingPacket(RoutingPacket* packet) = 0;
		virtual void SendOutOfBand(const NetAddress* addr, const char*, ...) = 0;
		virtual void AddReceiveTick() = 0;
		virtual void AddSendTick() = 0;
		virtual PeerAddress* GetCurrentPeer(PeerAddress* result) = 0;
		virtual const std::string* GetCurrentServerUrl(const std::string* result) = 0;
	};

    struct NetLibraryImplBase
	{
		virtual ~NetLibraryImplBase() = 0;
		virtual void CreateResources() = 0;
		virtual void RunFrame() = 0;
		virtual void Reset() = 0;
		virtual void SendData(const NetAddress* addr, const char*, unsigned __int64) = 0;
		virtual void SendReliableCommand(unsigned int, const char*, unsigned __int64) = 0;
		virtual void SendReliablePacket(unsigned int, const char*, unsigned __int64) = 0;
		virtual void SendUnreliablePacket(unsigned int, const char*, unsigned __int64) = 0;
		virtual void SendConnect(const std::string*, const std::string*) = 0;
		virtual bool HasTimedOut() = 0;
		virtual bool IsDisconnected() = 0;
		virtual void Flush() = 0;
		virtual int GetPing() = 0;
		virtual int GetVariance() = 0;
	};

	enum ConnectionState : __int32
	{
		CS_IDLE 			= 0x0,
		CS_INITING 			= 0x1,
		CS_INITRECEIVED 	= 0x2,
		CS_DOWNLOADING 		= 0x3,
		CS_DOWNLOADCOMPLETE = 0x4,
		CS_FETCHING 		= 0x5,
		CS_CONNECTING 		= 0x6,
		CS_CONNECTED 		= 0x7,
		CS_ACTIVE 			= 0x8
	};

	struct HttpClient
	{

	};

	struct HttpRequestHandle
	{

	};

	struct NetLibrary: public INetLibrary, public INetLibraryInherit, public ComponentHolderImpl<NetLibrary>
	{
		std::shared_ptr<NetLibraryImplBase> m_impl;
		std::shared_mutex m_implMutex;
		unsigned __int16 m_serverNetId;
		unsigned __int16 m_serverSlotId;
		unsigned __int16 m_hostNetID;
		unsigned int m_serverBase;
		unsigned int m_hostBase;
		unsigned __int64 m_serverTime;
		volatile ConnectionState m_connectionState;
		ConnectionState m_lastConnectionState;
		NetAddress m_currentServer;
		PeerAddress m_currentServerPeer;
		std::string m_currentServerUrl;
		std::string m_token;
		unsigned int m_lastConnect;
		unsigned int m_connectAttempts;
		unsigned int m_lastReconnect;
		unsigned int m_reconnectAttempts;
		HttpClient *m_httpClient;
		std::shared_ptr<HttpRequestHandle> m_handshakeRequest;
		unsigned int m_outSequence;
		unsigned int m_serverProtocol;
		std::string m_playerName;
		fwRefContainer<INetMetricSink> m_metricSink;
		std::string m_infoString;
		std::string m_targetContext;
		std::string m_richError;
		void* m_receiveEvent;
		bool m_disconnecting;
		char m_padding[0x237];
		fwEvent<std::string_view const &,std::string_view const &> OnTriggerServerEvent;
	};
}