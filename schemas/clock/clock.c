#include "dtc.h"
#include "schema.h"

static void clocks_check_names(struct node *root, struct node *node,
			       struct property *names, bool optional)
{
	const char *name = NULL;
	struct property *clocks, *clock_names;

	clocks = require_property(node, "clocks");
	clock_names = require_property(node, "clock-names");

	if (!clocks || !clock_names)
		return;

	for_each_propval_string(names, name) {
		struct of_phandle_args args;
		int ret;

		ret = propval_match_string(clock_names, name);
		if (ret < 0) {
			if (optional)
				continue;

			pr_err("clock '%s' not specified in node '%s'\n",
				name, node->fullpath);
			continue;
		}

		ret = propval_parse_phandle_with_args(root, clocks,
							"#clock-cells", ret,
							&args);
		if (ret < 0)
			pr_err("failed to parse specifier of clock '%s' in node '%s'\n",
				name, node->fullpath);
	}
}

static void clocks_check_count(struct node *root, struct node *node,
			       struct property *count_prop)
{
	struct property *clocks;
	cell_t count = propval_cell(count_prop);
	int ret;

	clocks = require_property(node, "clocks");
	if (!clocks)
		return;

	ret = propval_count_phandle_with_args(root, clocks, "#clock-cells");
	if (ret < 0)
		pr_err("failed to parse clocks property\n");
	else if (ret < count)
		pr_err("not enough clock specifiers (expected %u, got %d)\n",
			count, ret);
}

static void generic_checkfn_clocks(const struct generic_schema *schema,
				   struct node *root, struct node *node,
				   struct node *params, bool required)
{
	struct property *prop;

	if (!params) {
		pr_err("schema clocks requires arguments\n");
		return;
	}

	prop = get_property(params, "names");
	if (prop)
		clocks_check_names(root, node, prop, !required);

	prop = get_property(params, "count");
	if (prop)
		clocks_check_count(root, node, prop);
}
GENERIC_SCHEMA("clocks", clocks);
