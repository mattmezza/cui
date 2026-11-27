package cui

// InteractionNotificationCategoryV1 identifies a negotiated optional payload.
type InteractionNotificationCategoryV1 string

const (
	InteractionScalarV1            InteractionNotificationCategoryV1 = "scalar"
	InteractionTextV1              InteractionNotificationCategoryV1 = "text"
	InteractionSelectionV1         InteractionNotificationCategoryV1 = "selection"
	InteractionAttachmentActionV1  InteractionNotificationCategoryV1 = "attachment-action"
	InteractionDialogActionV1      InteractionNotificationCategoryV1 = "dialog-action"
	InteractionDialogCloseV1       InteractionNotificationCategoryV1 = "dialog-close"
	InteractionComboBoxChangeV1    InteractionNotificationCategoryV1 = "combobox-change"
	InteractionMenuCommandV1       InteractionNotificationCategoryV1 = "menu-command"
	InteractionDateChangeV1        InteractionNotificationCategoryV1 = "date-change"
	InteractionTimeChangeV1        InteractionNotificationCategoryV1 = "time-change"
	InteractionColorChangeV1       InteractionNotificationCategoryV1 = "color-change"
	InteractionButtonGroupChangeV1 InteractionNotificationCategoryV1 = "button-group-change"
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
	Value             *ValueNotificationV1
	AttachmentAction  *AttachmentActionNotificationV1
	DialogAction      *DialogActionNotificationV1
	DialogClose       *DialogCloseNotificationV1
	ComboBoxChange    *ComboBoxChangeNotificationV1
	MenuCommand       *MenuCommandNotificationV1
	DateChange        *DateChangeNotificationV1
	TimeChange        *TimeChangeNotificationV1
	ColorChange       *ColorChangeNotificationV1
	ButtonGroupChange *ButtonGroupNotificationV1
}
