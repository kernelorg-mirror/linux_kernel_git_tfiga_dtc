#include "schema.h"

static void generic_checkfn_i2c_device(const struct generic_schema *schema,
				       struct node *root, struct node *node,
				       struct node *params, bool required)
{
	struct property *prop;
	prop = require_property(node, "reg");
	if (!prop)
		return;

	if (prop->val.len != sizeof(cell_t))
		node_err(node, "i2c-bus expects reg property to be a single cell\n");

	/* TODO: Check if parent device is an i2c bus. */
}
GENERIC_SCHEMA("i2c-device", i2c_device);

static void generic_checkfn_i2c_bus(const struct generic_schema *schema,
				    struct node *root, struct node *node,
				    struct node *params, bool required)
{
	struct property *prop;
	cell_t val;

	prop = require_property(node, "#address-cells");
	if (!prop)
		return;

	val = propval_cell(prop);
	if (val != 1)
		node_err(node, "i2c-bus requires #address-cells == 1\n");

	prop = require_property(node, "#size-cells");
	if (!prop)
		return;

	val = propval_cell(prop);
	if (val != 0)
		node_err(node, "i2c-bus requires #size-cells == 0\n");
}
GENERIC_SCHEMA("i2c-bus", i2c_bus);
