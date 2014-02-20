/*
 * Copyright (C) 2013 Stephen Warren <swarren-3lzwWm7+Weoh9ZMKESR00Q@public.gmane.org>
 *
 * Copyright (C) 2014 Samsung Electronics Co., Ltd.
 *	Tomasz Figa <t.figa-Sze3O3UU22JBDgjK7y7TUQ@public.gmane.org>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307
 *                                                                   USA
 */

#include "schema.h"

static struct schema_checker schema_list = {
	.next = &schema_list,
};

int schema_check_node(struct node *root, struct node *node)
{
	const struct schema_checker *checker;
	int match;
	int checked = 0;

	checker = schema_list.next;
	for (; checker != &schema_list; checker = checker->next) {
		match = checker->matchfn(node, checker);
		if (!match)
			continue;

		pr_info("Node %s matches checker %s at level %d\n",
			node->fullpath, checker->name, match);

		checker->checkfn(root, node, checker);
		checked = 1;
	}

	/*
	 * FIXME: this is too noisy right now. Make it optional until schemas
	 * for most bindings are implemented.
	 */
	if (!checked) {
		pr_warn("no schema for node %s\n", node->fullpath);
		return 0;
	}

	/*
	 * FIXME: grab validation state from global somewhere.
	 * Using global state avoids having check return values after every
	 * function call, thus making the code less verbose and appear more
	 * assertion-based.
	 */
	return 0;
}

int schema_match_path(struct node *node, const struct schema_checker *checker)
{
	return !strcmp(node->fullpath, checker->u.path.path);
}

int schema_match_compatible(struct node *node,
				const struct schema_checker *checker)
{
	struct property *compat_prop;
	int index;
	const char *node_compat;
	const char **test_compats;

	compat_prop = get_property(node, "compatible");
	if (!compat_prop)
		return 0;

	/*
	 * Match with any compatible value of schema with any compatible
	 * value of node being verified.
	 */
	for (node_compat = compat_prop->val.val, index = 0;
			*node_compat;
			node_compat += strlen(node_compat) + 1, index++) {
		for (test_compats = checker->u.compatible.compats;
				*test_compats; test_compats++) {
			if (!strcmp(node_compat, *test_compats))
				return 1;
		}
	}

	return 0;
}

struct property *schema_get_param(struct node *params, const char *name)
{
	if (!params)
		return NULL;

	return get_property(params, name);
}

int schema_get_param_cell(struct node *params, const char *name, cell_t *val)
{
	struct property *prop;

	prop = schema_get_param(params, name);
	if (!prop)
		return -ENOENT;

	if (!prop->val.len)
		return -EINVAL;

	*val = propval_cell(prop);
	return 0;
}

struct property *require_property(struct node *node, const char *name)
{
	struct property *prop;

	prop = get_property(node, name);
	if (!prop) {
		/*
		 * FIXME: set global error state. The same comment applies
		 * everywhere.
		 */
		pr_err("node '%s' missing '%s' property\n",
			node->fullpath, name);
	}

	return prop;
}

static void check_required_property(struct node *node, struct property *schema)
{
	struct property *prop;

	prop = require_property(node, schema->name);
	if (!prop)
		return;

	if (schema->val.len
	    && (schema->val.len != prop->val.len
	    || memcmp(schema->val.val, prop->val.val, prop->val.len)))
		pr_err("node %s with wrong constant value of property %s\n",
			node->fullpath, schema->name);
}

static void check_optional_property(struct node *node, struct property *schema)
{
	struct property *prop;

	prop = get_property(node, schema->name);
	if (!prop)
		return;

	check_required_property(node, schema);
}

/*
 * FIXME: Use a more generic solution, which does not rely on linker
 * specific features.
 */
extern const struct generic_schema __start_generic_schemas;
extern const struct generic_schema __stop_generic_schemas;

static void check_generic_schema(struct node *root, struct node *node,
					const char *name,
					struct node *schema_node,
					bool required)
{
	const struct generic_schema *gs;
	int i;
	bool checked = false;
	unsigned int count = &__stop_generic_schemas - &__start_generic_schemas;

	pr_info("running schema \"%s\"\n", name);

	gs = &__start_generic_schemas;
	for (i = 0; i < count; ++i, ++gs) {
		if (strcmp(gs->name, name))
			continue;

		gs->checkfn(gs, root, node, schema_node, required);

		checked = true;
	}

	if (!checked)
		pr_err("schema \"%s\" not found\n", name);
}

static void check_dtss_schema(struct node *root, struct node *node,
			      const struct schema_checker *checker)
{
	struct property *prop_schema;
	struct node *schema = checker->node, *node_schema;

	for_each_property(schema, prop_schema) {
		if (!strcmp(prop_schema->name, "compatible")
		    || !strcmp(prop_schema->name, "device_type"))
			continue;

		switch (prop_schema->type) {
		case PROPERTY_DATA:
			if (prop_schema->flags & PROPERTY_FLAG_OPTIONAL)
				check_optional_property(node, prop_schema);
			else
				check_required_property(node, prop_schema);
			break;

		case PROPERTY_REQUIRE:
			check_generic_schema(root, node, prop_schema->name,
						NULL, true);
			break;

		case PROPERTY_USE:
			check_generic_schema(root, node, prop_schema->name,
						NULL, false);
			break;
		}
	}

	for_each_child(schema, node_schema) {
		switch (node_schema->type) {
		case NODE_DATA:
			/* TODO: verify subnodes */
			break;

		case NODE_REQUIRE:
			check_generic_schema(root, node, node_schema->name,
						node_schema, true);
			break;

		case NODE_USE:
			check_generic_schema(root, node, node_schema->name,
						node_schema, false);
			break;
		}
	}

	/* TODO: detect unknown properties */
}

void build_schema_list(struct boot_info *schema_tree)
{
	struct node *root, *schema;

	root = get_node_by_path(schema_tree->dt, "/");
	if (!root) {
		pr_err("schema file missing / node\n");
		return;
	}

	for_each_child(root, schema) {
		struct schema_checker *sc = xmalloc(sizeof(*sc));
		struct property *prop;

		sc->node = schema;
		sc->checkfn = check_dtss_schema;
		sc->name = schema->name;

		for_each_property(schema, prop)
			if (prop->type == PROPERTY_MATCH)
				goto found_match;

		pr_err("schema '%s' without matching key\n", sc->name);
		free(sc);
		continue;

found_match:
		if (!strcmp(prop->name, "compatible")) {
			int count;
			const char **compats;
			const char *compat;

			count = propval_string_count(schema, prop) + 1;
			compats = xmalloc(count * sizeof(*compats));

			sc->u.compatible.compats = compats;

			while ((compat = propval_next_string(prop, compat))) {
				*compats = compat;
				++compats;
			}
			*compats = NULL;

			sc->matchfn = schema_match_compatible;
			sc->next = schema_list.next;
			schema_list.next = sc;
		} else if (!strcmp(prop->name, "device_type")) {
			sc->u.type.type = propval_next_string(prop, NULL);
			sc->next = schema_list.next;
			schema_list.next = sc;
		} else if (!strcmp(prop->name, "path")) {
			sc->u.path.path = propval_next_string(prop, NULL);
			sc->matchfn = schema_match_path;
			sc->next = schema_list.next;
			schema_list.next = sc;
		} else {
			pr_err("wrong schema key type\n");
			free(sc);
		}
	}
}
