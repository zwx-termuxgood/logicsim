#include "components/MemoryDefinition.h"

namespace Components {
std::unique_ptr<Definition> createRomDefinition() { return std::make_unique<MemoryDefinition>("rom"); }
} // namespace Components
