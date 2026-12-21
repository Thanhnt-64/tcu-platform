#include "Binding.hpp"
#include "ConfigApplyStatusMgr.hpp"
#include "ConfigInputMgr.hpp"
#include "ConfigMgr.hpp"
#include "ConfigMgrProxy.hpp"
#include "ConfigStoreMgr.hpp"
#include "ConfigSubMgr.hpp"
#include "ConfigValidateMgr.hpp"
#include "SocketBindings.hpp"
#include "StorageWorker.hpp"

// Compile declarations together without constructing/linking unfinished classes.
#include <type_traits>
static_assert(std::is_base_of_v<tcu::config::IConfigMgr, tcu::config::ConfigMgrProxy>);
static_assert(
    std::is_base_of_v<tcu::config::service::IConfigProvider, tcu::config::service::ConfigMgr>);
