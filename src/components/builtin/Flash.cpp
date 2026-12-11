#include "components/MemoryDefinition.h"

namespace Components {
std::unique_ptr<Definition> createFlashDefinition() { return std::make_unique<MemoryDefinition>("flash"); }
} // namespace Components
