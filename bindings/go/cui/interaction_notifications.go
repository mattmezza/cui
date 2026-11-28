package cui

import "errors"

// ErrTreeRowActivationUnavailable indicates an older or incompatible provider.
var ErrTreeRowActivationUnavailable = errors.New("Tree row activation requires a compatible CUI bridge")

// InteractionNotificationCategoryV1 identifies a negotiated optional payload.
type InteractionNotificationCategoryV1 string

const (
	InteractionScalarV1                InteractionNotificationCategoryV1 = "scalar"
	InteractionTextV1                  InteractionNotificationCategoryV1 = "text"
	InteractionSelectionV1             InteractionNotificationCategoryV1 = "selection"
	InteractionAttachmentActionV1      InteractionNotificationCategoryV1 = "attachment-action"
	InteractionDialogActionV1          InteractionNotificationCategoryV1 = "dialog-action"
	InteractionDialogCloseV1           InteractionNotificationCategoryV1 = "dialog-close"
	InteractionComboBoxChangeV1        InteractionNotificationCategoryV1 = "combobox-change"
	InteractionMenuCommandV1           InteractionNotificationCategoryV1 = "menu-command"
	InteractionDateChangeV1            InteractionNotificationCategoryV1 = "date-change"
	InteractionTimeChangeV1            InteractionNotificationCategoryV1 = "time-change"
	InteractionColorChangeV1           InteractionNotificationCategoryV1 = "color-change"
	InteractionCommandV1               InteractionNotificationCategoryV1 = "command"
	InteractionTreeChangeV1            InteractionNotificationCategoryV1 = "tree-change"
	InteractionTreeActivationV1        InteractionNotificationCategoryV1 = "tree-activation"
	InteractionInputSubmitV1           InteractionNotificationCategoryV1 = "input-submit"
	InteractionDisclosureChangeV1      InteractionNotificationCategoryV1 = "disclosure-change"
	InteractionDataTableV1             InteractionNotificationCategoryV1 = "data-table-interaction"
	InteractionDataTableRowHeaderV1    InteractionNotificationCategoryV1 = "data-table-row-header"
	InteractionDataTableColumnV1       InteractionNotificationCategoryV1 = "data-table-geometry"
	InteractionDataTableSelectionSetV1 InteractionNotificationCategoryV1 = "data-table-selection-set"
	InteractionButtonGroupChangeV1     InteractionNotificationCategoryV1 = "button-group-change"
)

// PickerNotificationMetadataV1 carries the captured owner and ordinary
// snapshot. Node can become stale. Frame identifies the completed step.
type PickerNotificationMetadataV1 struct {
	Handle   Handle
	Node     *Node
	NodeKind uint32
	Frame    uint64
	Legacy   LegacySnapshotV1
}

// DateChangeNotificationV1 captures one Gregorian date from a Calendar or DatePicker.
type DateChangeNotificationV1 struct {
	PickerNotificationMetadataV1
	Date Date
}

// TimeChangeNotificationV1 captures a 24-hour time from a default TimeField.
type TimeChangeNotificationV1 struct {
	PickerNotificationMetadataV1
	Time Time
}

// ColorChangeNotificationV1 captures an unsigned packed RRGGBBAA value from a ColorPicker.
type ColorChangeNotificationV1 struct {
	PickerNotificationMetadataV1
	RGBA uint32
}

// CommandReasonV1 distinguishes a query edit, an Item selection and an Item invocation.
type CommandReasonV1 uint32

const (
	CommandQueryV1 CommandReasonV1 = iota + 1
	CommandSelectionV1
	CommandActivateV1
)

// CommandSourceV1 identifies the available origin of a retained Command event.
type CommandSourceV1 uint16

const (
	CommandSourceUnknownV1 CommandSourceV1 = iota
	CommandSourceProgrammaticV1
	CommandSourcePointerV1
	CommandSourceKeyboardV1
	CommandSourceAccessibilityV1
)

// CommandNotificationV1 owns a Command or Item event from the shared queue.
// For Query and Selection, RelatedHandle identifies the selected Item or is zero
// when a query leaves no selection. For Activate it identifies the owning Command.
// Query is present for both change reasons. EventIndex is present only when known.
type CommandNotificationV1 struct {
	Handle        Handle
	Node          *Node
	NodeKind      uint32
	Frame         uint64
	Legacy        LegacySnapshotV1
	Reason        CommandReasonV1
	RelatedHandle Handle
	RelatedNode   *Node
	Query         *string
	Source        CommandSourceV1
	EventIndex    *uint32
}

// TreeSelectionChangeV1 captures the old and new Item identities. PreviousHandle
// is zero if there was no previous selection. Node pointers resolve at poll time.
type TreeSelectionChangeV1 struct {
	PreviousHandle Handle
	PreviousNode   *Node
	SelectedHandle Handle
	SelectedNode   *Node
}

// TreeExpansionChangeV1 captures the final expansion of the origin Item and the
// identity of its owning Tree.
type TreeExpansionChangeV1 struct {
	TreeHandle Handle
	TreeNode   *Node
	Expanded   bool
}

// TreeChangeNotificationV1 owns one net Tree change from a completed step.
// Exactly one of Selection and Expansion is nonnil. The origin is the Tree for
// selection and the branch Item for expansion. Source and EventIndex report
// evidence independently, so an index may be present with an unknown source.
type TreeChangeNotificationV1 struct {
	Handle     Handle
	Node       *Node
	NodeKind   uint32
	Frame      uint64
	Legacy     LegacySnapshotV1
	Source     ActivationSourceV1
	EventIndex *uint32
	Selection  *TreeSelectionChangeV1
	Expansion  *TreeExpansionChangeV1
}

// TreeActivationNotificationV1 owns an invoked Item and the historical
// identity of its Tree. The two Node pointers resolve at poll time.
type TreeActivationNotificationV1 struct {
	Handle     Handle
	Node       *Node
	NodeKind   uint32
	Frame      uint64
	Legacy     LegacySnapshotV1
	TreeHandle Handle
	TreeNode   *Node
	Source     ActivationSourceV1
	EventIndex *uint32
}

// DisclosureChangeNotificationV1 owns the previous and final expanded values
// and historical identities. Node is the affected Item or Collapsible.
// OwnerNode is its Accordion or the Collapsible itself. Both pointers are
// optional. EventIndex is relative to Frame when present.
type DisclosureChangeNotificationV1 struct {
	Handle      Handle
	Node        *Node
	NodeKind    uint32
	Frame       uint64
	Legacy      LegacySnapshotV1
	OwnerHandle Handle
	OwnerNode   *Node
	Previous    bool
	Expanded    bool
	Source      ActivationSourceV1
	EventIndex  *uint32
}

// ButtonGroupNotificationV1 adds the historical owner and legacy snapshot to
// the copied selection change.
type ButtonGroupNotificationV1 struct {
	Handle Handle
	Legacy LegacySnapshotV1
	ButtonGroupChange
}

// InteractionNotificationV1 owns one retained interaction snapshot. Exactly
// one field is nonnil. Node pointers are optional and can become stale.
type InteractionNotificationV1 struct {
	Value                 *ValueNotificationV1
	AttachmentAction      *AttachmentActionNotificationV1
	DialogAction          *DialogActionNotificationV1
	DialogClose           *DialogCloseNotificationV1
	ComboBoxChange        *ComboBoxChangeNotificationV1
	MenuCommand           *MenuCommandNotificationV1
	DateChange            *DateChangeNotificationV1
	TimeChange            *TimeChangeNotificationV1
	ColorChange           *ColorChangeNotificationV1
	Command               *CommandNotificationV1
	TreeChange            *TreeChangeNotificationV1
	TreeActivation        *TreeActivationNotificationV1
	InputSubmit           *InputSubmitNotificationV1
	DisclosureChange      *DisclosureChangeNotificationV1
	DataTableInteraction  *DataTableInteractionNotificationV1
	DataTableRowHeader    *DataTableRowHeaderNotificationV1
	DataTableColumn       *DataTableColumnNotificationV1
	DataTableSelectionSet *DataTableSelectionSetNotificationV1
	ButtonGroupChange     *ButtonGroupNotificationV1
}
