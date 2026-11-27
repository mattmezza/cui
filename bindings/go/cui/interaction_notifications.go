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
	InteractionButtonGroupChangeV1 InteractionNotificationCategoryV1 = "button-group-change"
)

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
	ButtonGroupChange *ButtonGroupNotificationV1
}
