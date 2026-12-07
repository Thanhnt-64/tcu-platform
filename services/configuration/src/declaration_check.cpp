#include "tcu/config/Binding.hpp"
#include "tcu/config/ConfigMgrProxy.hpp"
#include "tcu/config/service/ConfigMgr.hpp"
#include "tcu/config/service/ConfigInputMgr.hpp"
#include "tcu/config/service/ConfigStoreMgr.hpp"
#include "tcu/config/service/ConfigValidateMgr.hpp"
#include "tcu/config/service/ConfigSubMgr.hpp"
#include "tcu/config/service/ConfigApplyStatusMgr.hpp"
#include "tcu/config/service/StorageWorker.hpp"
#include "tcu/config/service/SocketBindings.hpp"

// Compile declarations together without constructing/linking unfinished classes.
#include <type_traits>
static_assert(std::is_base_of_v<tcu::config::IConfigMgr, tcu::config::ConfigMgrProxy>);
static_assert(std::is_base_of_v<tcu::config::service::IConfigProvider,
                              tcu::config::service::ConfigMgr>);
