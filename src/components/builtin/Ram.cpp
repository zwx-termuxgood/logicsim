#include "components/MemoryDefinition.h"

namespace Components {
std::unique_ptr<Definition> createRamDefinition() { return std::make_unique<MemoryDefinition>("ram"); }
} // namespace Components
