# Eye Specialization

## Purpose

We give stylized eyes a controllable inner depth and stable outer highlights while fitting the artwork, rigging and existing NPR material setup of each character.

## ADDED Requirements

### Requirement: Stable eye depth and optical sampling

The eye material MUST support a flat and perspective parallax path. Iris and pupil MUST share the inner acquisition coordinates. The outer highlight MUST use independent coordinates. Sample offsets MUST respect the eye region and atlas bounds, and unsupported advanced modes MUST have an explicit diagnostic.

#### Scenario: Shift the observing camera around the eye
- **WHEN** a valid eye is rendered at multiple angles with non-zero depth
- **THEN** the inner features move relative to outer highlights while the pupil remains aligned with the iris
- **AND** zero depth produces no additional parallax and atlas sampling does not cross into a neighboring region

### Requirement: Independent artistic controls

The eye material MUST expose explicitly typed controls for iris size and color, pupil shape and color, outer highlights, and eye-area masking. It MUST support independent illumination or coverage controls for the cornea, eye white and eyelid shading as defined by backend capabilities.

#### Scenario: Edit a separated pupil on an eye with outer highlights
- **WHEN** a user changes pupil radius or color
- **THEN** the inner pupil changes without relocating the outer highlight
- **AND** unsupported color segmentation or light controls produce an actionable diagnostic

### Requirement: Save and resolve eye settings

The system MUST validate eye appearance and layout, resolve profile and sparse overrides, and apply or restore owned material slots without disturbing cooperating effects or an external replacement. A valid shared-slot layout MUST support separate left and right configurations.

#### Scenario: Save explicit zero and reopen
- **WHEN** an artist saves zero depth in a local override with a nonzero profile depth and reloads the character
- **THEN** zero remains effective until the local override is removed
- **AND** a separately configured slot or eye retains its own value

#### Scenario: Apply or restore with a changed source
- **WHEN** a slot no longer has its expected material or supplied binding data is invalid
- **THEN** the system does not overwrite that slot or partially apply the requested operation

### Requirement: Edit Eye in the shared NPR workspace

The editor MUST present a dedicated Eye page in Specialized NPR with role and slot context, a close preview with source comparison and depth debugging, and transactional parameter updates, save and reset.

#### Scenario: Compare Eye with the source
- **WHEN** an artist edits eye depth, changes view or light, or switches to source comparison
- **THEN** the shared preview shows the selected state while the production material changes only through an explicit apply

### Requirement: Record material and GPU acceptance

Delivery MUST include actual UE assets, advanced-mode comparison, camera and light captures, geometry and character coverage, regression, performance and packaging evidence. Each evidence record MUST describe its model, engine, backend and validation scope.

#### Scenario: Evaluate multiple eye backends
- **WHEN** a test run compares core and advanced optical techniques against reference geometry
- **THEN** the report records observed visual differences, limitations and measured cost separately from shader compile and cook status
