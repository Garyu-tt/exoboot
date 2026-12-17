# Guest-mode settings: platform author review

Date: 2026-12-17. This is the platform author's narrow source review, not an
independent approval of service authorization or a runtime test.

- `Settings::guest_mode` defaults to false, preserving existing profiles that
  have no `guest_mode` field.
- The existing strict boolean parser accepts only `0` and `1`; malformed values
  follow the existing settings-error path. Atomic settings output includes the
  same field as `guest_mode=0` or `guest_mode=1`, without credentials.
- Process-specific offline QA profile selection and its frozen-directory rules
  are unchanged by this addition.
- This setting is policy input only. The service layer must prevent a guest
  session from loading, importing, persisting, or deleting an owner key, and
  must reject privileged actions at dispatch/execution boundaries. Changing the
  checkbox must not itself persist or import a key. These service rules require
  their own independent review; the platform serializer does not enforce them.
- Existing settings parsing returns defaults plus a warning after any parse
  failure. The root was explicitly informed that a startup warning must not
  silently promote a previously guest profile into automatic owner-key access.

The source delta contains one settings field, one strict read, and one write.
No application compilation or device operation was performed for this review.
