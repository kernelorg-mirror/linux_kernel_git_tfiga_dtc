#include "schema.h"

static void check_gpios_named(const struct generic_schema *schema,
			      struct node *root, struct node *node,
			      struct node *params, bool required,
			      const char *prop_name)
{
	struct property *prop;
	cell_t count;
	int ret;
	int i;

	ret = schema_get_param_cell(params, "count", &count);
	if (ret < 0) {
		schema_err(schema, "missing schema argument: 'count'\n");
		return;
	}

	if (required)
		prop = require_property(node, prop_name);
	else
		prop = get_property(node, prop_name);
	if (!prop)
		return;

	for (i = 0; i < count; ++i) {
		struct of_phandle_args args;

		ret = propval_parse_phandle_with_args(root, prop,
						"#gpio-cells", i, &args);
		if (ret < 0)
			pr_err("failed to parse gpio specifier %d in '%s' property of node '%s'\n",
				i, prop_name, node->fullpath);
	}
}

static void generic_checkfn_gpios(const struct generic_schema *schema,
				  struct node *root, struct node *node,
				  struct node *params, bool required)
{
	check_gpios_named(schema, root, node, params, required, "gpios");
}
GENERIC_SCHEMA("gpios", gpios);

static void generic_checkfn_named_gpios(const struct generic_schema *schema,
					struct node *root, struct node *node,
					struct node *params, bool required)
{
	struct property *prop;
	const char *name;

	prop = schema_get_param(params, "name");
	if (!prop) {
		schema_err(schema, "missing schema argument: 'name'\n");
		return;
	}

	name = propval_next_string(prop, NULL);

	check_gpios_named(schema, root, node, params, required, name);
}
GENERIC_SCHEMA("named-gpios", named_gpios);

static void generic_checkfn_gpio_provider(const struct generic_schema *schema,
					  struct node *root, struct node *node,
					  struct node *params, bool required)
{
	struct property *prop;
	cell_t cells, val;
	int ret;

	ret = schema_get_param_cell(params, "cells", &cells);
	if (ret < 0) {
		schema_err(schema, "missing schema argument: 'cells'\n");
		return;
	}

	prop = require_property(node, "gpio-controller");
	if (!prop)
		return;

	prop = require_property(node, "#gpio-cells");
	if (!prop)
		return;

	val = propval_cell(prop);
	if (val != cells) {
		pr_err("wrong value of #interrupt-cells property in node '%s' (expected %u, got %u)\n",
			node->fullpath, cells, val);
		return;
	}
}
GENERIC_SCHEMA("gpio-provider", gpio_provider);
