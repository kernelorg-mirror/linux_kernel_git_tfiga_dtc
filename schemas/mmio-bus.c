#include "schema.h"

static unsigned int get_address_cells(struct node *node)
{
	struct property *prop;

	prop = get_property(node->parent, "#address-cells");
	if (!prop) {
		pr_warn("missing #address-cells property, assuming 2\n");
		return 2;
	}

	return propval_cell(prop);
}

static unsigned int get_size_cells(struct node *node)
{
	struct property *prop;

	prop = get_property(node->parent, "#size-cells");
	if (!prop) {
		pr_warn("missing #size-cells property, assuming 1\n");
		return 1;
	}

	return propval_cell(prop);
}

static void generic_checkfn_mmio_device(const struct generic_schema *schema,
					struct node *root, struct node *node,
					struct node *params, bool required)
{
	struct property *prop;
	cell_t count;
	unsigned int address_cells, size_cells;

	if (!params) {
		pr_err("schema mmio-device requires arguments\n");
		return;
	}

	prop = get_property(params, "reg-count");
	if (!prop) {
		pr_err("schema mmio-device requires reg-count argument\n");
		return;
	}

	count = propval_cell(prop);
	if (!count) {
		pr_err("wrong number of reg entries requested\n");
		return;
	}

	if (!node->parent) {
		pr_err("root node can not be an mmio-device\n");
		return;
	}

	address_cells = get_address_cells(node);
	size_cells = get_size_cells(node);

	prop = require_property(node, "reg");
	if (!prop)
		return;

	if (prop->val.len % (address_cells + size_cells))
		pr_err("malformed reg property - not a multiple of (#address-cells + #size-cells)\n");

	if (prop->val.len < count * (address_cells + size_cells))
		pr_err("not enough entries in reg property - expected %u\n", count);
}
GENERIC_SCHEMA("mmio-device", mmio_device);

static void generic_checkfn_mmio_bus(const struct generic_schema *schema,
				     struct node *root, struct node *node,
				     struct node *params, bool required)
{
	struct property *prop;
	cell_t val;

	prop = require_property(node, "#address-cells");
	if (!prop)
		return;

	val = propval_cell(prop);
	if (val < 1)
		pr_err("mmio-bus requires positive #address-cells value\n");

	prop = require_property(node, "#size-cells");
	if (!prop)
		return;

	val = propval_cell(prop);
	if (val < 1)
		pr_err("mmio-bus requires positive #size-cells value\n");
}
GENERIC_SCHEMA("mmio-bus", mmio_bus);
