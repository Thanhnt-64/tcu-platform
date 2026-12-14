#include "Binding.hpp"
#include "ConfigMgrProxy.hpp"
#include "ConfigMgr.hpp"
#include "ConfigInputMgr.hpp"
#include "ConfigStoreMgr.hpp"
#include "ConfigValidateMgr.hpp"
#include "ConfigSubMgr.hpp"
#include "ConfigApplyStatusMgr.hpp"
#include "StorageWorker.hpp"
#include "SocketBindings.hpp"

// Compile declarations together without constructing/linking unfinished classes.
#include <type_traits>
static_assert(std::is_base_of_v<tcu::config::IConfigMgr, tcu::config::ConfigMgrProxy>);
static_assert(std::is_base_of_v<tcu::config::service::IConfigProvider,
                              tcu::config::service::ConfigMgr>);
