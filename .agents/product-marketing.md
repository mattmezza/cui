# CUI product marketing context

Updated 2026-12-02. Draft grounded in PRODUCT.md, public headers, the native starter guide and the current component manifest. No user research or performance benchmark is implied.

## Product and audience
CUI is an MIT-licensed portable C11 user interface library for developers adding UI to native applications, custom hosts and tools. Its layers separate the core, reusable behavior and themed components. Developers retain application state and integrate independent hosts and renderers. Browser examples compile the real C implementation to WebAssembly.

The primary audience is C application developers who value explicit ownership and control of their existing stack. Their main job is to compose usable interfaces without moving their application to another implementation language. Secondary audiences evaluate custom renderer integrations and the documented language bindings.

## Positioning and evidence
Use “Beautiful interfaces. Plain C.” and “Make something worth clicking.” as the website's main message. Explain portable C11, explicit state, the layered architecture and independent adapters with links to their contracts. The 78-entry catalog is an inventory of reference families, not proof of complete behavior or binding parity. Live demos show implementation examples; platform acceptance is described by the platform matrix. No compile-time or runtime speed comparison has been established.

The native source bundle includes the two-file example, CUI sources, fonts and a Makefile. External tools and SDL3, FreeType and HarfBuzz development packages are prerequisites. Do not promise dependency-free builds. Primary conversion: read prerequisites, download the source bundle and build the native starter. Secondary conversion: try a live component and inspect its API/limitations.

## Voice and boundaries
Direct, warm, precise and lightly playful. The user's inspiration is “life is too beautiful to spend it waiting for the rust compiler”; use its enthusiasm for making things without unsupported compiler comparisons. Prefer concrete examples over framework superlatives. Use actual CUI captures for product proof and distinguish abstract generated artwork from product screenshots. Do not invent customers, testimonials, adoption figures, benchmarks or universal platform support.

## Objections and scope
For “does it work with my renderer?”, link the integration contracts and platform evidence. For “are all components complete?”, link each family's scope and limitations. For “can I use another language?”, link binding coverage and authoring guides; do not imply API parity. Customer language, observed conversion metrics and externally researched competitor claims are not available.
