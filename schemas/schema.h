#ifndef _SCHEMAS_SCHEMA_H
#define _SCHEMAS_SCHEMA_H

#include "dtc.h"

struct schema_checker;

typedef int (schema_matcher_func)(struct node *node,
					const struct schema_checker *checker);
typedef void (schema_checker_func)(struct node *root, struct node *node,
					const struct schema_checker *checker);

struct schema_checker {
	const char *name;
	schema_matcher_func *matchfn;
	schema_checker_func *checkfn;
	struct node *node;
	union {
		struct {
			const char *path;
		} path;
		struct {
			const char **compats;
		} compatible;
		struct {
			const char *type;
		} type;
	} u;
	struct schema_checker *next;
};

int schema_check_node(struct node *root, struct node *node);

int schema_match_path(struct node *node, const struct schema_checker *checker);
int schema_match_compatible(struct node *node,
				const struct schema_checker *checker);

#define SCHEMA_MATCH_PATH(_name_, _path_) \
	struct schema_checker schema_checker_##_name_ = { \
		.name = #_name_, \
		.matchfn = schema_match_path, \
		.checkfn = checkfn_##_name_, \
		.u.path.path = _path_, \
	};

#define SCHEMA_MATCH_COMPATIBLE(_name_) \
	struct schema_checker schema_checker_##_name_ = { \
		.name = #_name_, \
		.matchfn = schema_match_compatible, \
		.checkfn = checkfn_##_name_, \
		.u.compatible.compats = compats_##_name_, \
	};

struct generic_schema;

typedef void (generic_schema_checker_func)(const struct generic_schema *schema,
					   struct node *root, struct node *node,
					   struct node *params, bool required);

struct generic_schema {
	const char *name;
	generic_schema_checker_func *checkfn;
};

#define __used		__attribute__((__used__))
#define __section(S)	__attribute__ ((__section__(#S)))

#define GENERIC_SCHEMA(_dt_name_, _name_)				\
	static const struct generic_schema generic_schema_##_name_	\
		__used __section(generic_schemas) = {			\
			.name = _dt_name_,				\
			.checkfn = generic_checkfn_##_name_,		\
	};

struct property *require_property(struct node *node, const char *propname);
struct property *schema_get_param(struct node *params, const char *name);
int schema_get_param_cell(struct node *params, const char *name, cell_t *val);

void build_schema_list(struct boot_info *schema_tree);

#define schema_err(s,fmt,args...)	pr_err("%s: " fmt, (s)->name, ##args)
#define schema_warn(s,fmt,args...)	pr_warn("%s: " fmt, (s)->name, ##args)
#define schema_info(s,fmt,args...)	pr_info("%s: " fmt, (s)->name, ##args)

#define node_err(n,fmt,args...)		pr_err("%s: " fmt, (n)->fullpath, ##args)
#define node_warn(n,fmt,args...)	pr_warn("%s: " fmt, (n)->fullpath, ##args)
#define node_info(n,fmt,args...)	pr_info("%s: " fmt, (n)->fullpath, ##args)

#endif
