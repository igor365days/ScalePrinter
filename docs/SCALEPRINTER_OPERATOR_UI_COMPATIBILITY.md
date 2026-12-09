# ScalePrinter operator UI compatibility contract

## Reference implementation

The legacy application `Common_v0_33_BLE_ScalePrinter_v0_8.ino` is the authoritative reference for the ScalePrinter operator workflow and visible interaction model.

The modular implementation must preserve the established operator experience and business logic. It must not invent a replacement UI or introduce workflows that are absent from the reference application.

## Product selection

- Show products from the product catalog as visible, clickable cards/items.
- The operator selects a product by clicking its card.
- Apply the selected product's data to the main application page: product name, composition, price per kg, and product code.
- Keep the product name, composition, and price editable on the main page, as in the reference application.
- Product identifiers may be used internally in application state or hidden request parameters. They must never be exposed as fields the operator is expected to enter.

## Label template selection

- Show templates as visible, clickable cards/items.
- Each template card should present the available preview, name, description, and dimensions, matching the reference application's information hierarchy.
- The operator selects a template by clicking its card.
- Template identifiers may be used internally only; never ask the operator to type an ID.

## Main operator page

Preserve the legacy workflow and its relevant controls:
- selected product information and editable product fields;
- selected template name, description, and dimensions;
- current weight and related calculated/displayed values;
- manual weight entry and print action where supported by the existing application;
- navigation to product and template selection.

## Non-negotiable constraints

- No visible/manual product-ID or template-ID input.
- Do not replace card selection with text entry, dropdowns, or a newly invented workflow unless the reference application itself uses that interaction.
- Do not change established operator business logic merely to fit a new internal architecture.
- Internal IDs and transport details are implementation concerns, not operator tasks.
- Catalog upload/maintenance controls are separate from normal operator selection and must not obstruct the established click-to-select workflow.

## Acceptance criteria

1. An operator can select a product by clicking its visible card; no ID typing is required.
2. Selecting a product applies its catalog data to the main page.
3. An operator can select a label template by clicking its visible card; no ID typing is required.
4. Template cards expose the same essential visual information as the legacy application: preview, name, description, dimensions.
5. The main page retains the legacy editable product fields and weighing/printing workflow.
6. The implementation is reviewed against the legacy v0.8 source before declaring UI parity.

This contract records the user's explicit correction: the old ScalePrinter v0.8 already provides the intended operator interface. It is the model to preserve, not a reason to invent another one.
