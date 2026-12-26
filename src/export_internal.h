#ifndef NEWLANG_EXPORT_INTERNAL_H
#define NEWLANG_EXPORT_INTERNAL_H

#include "c_names_internal.h"
#include "ordinary_integer_internal.h"
#include "semantic_internal.h"

/* The C form of one parameter of an exported function (section 31.1). It
 * depends on the declaration alone, never on how the body represents it. */
typedef enum {
    NL_EXPORT_VALUE,          /* V value */
    NL_EXPORT_OPTIONAL_VALUE, /* const V *, read once at the entry */
    NL_EXPORT_REFERENCE,      /* V *, `count` elements */
    NL_EXPORT_SPAN,           /* V *, size_t */
    NL_EXPORT_TEXT,           /* const char *, up to its first zero */
    NL_EXPORT_FOREIGN         /* T *, a type of C (section 31.2) */
} NLExportForm;

typedef struct {
    NLExportForm form;
    NLTypeId value; /* V */
    size_t count;
    bool writable, nonnull;
} NLExportParameter;

static inline bool nl_export_scalar(const NLSemanticContext *c, NLTypeId type)
{
    const NLSemanticTypeKind kind = c->types[type - 1].view.kind;
    return kind == NL_TYPE_BOOL || kind == NL_TYPE_BYTE ||
           nl_integer_representation(nl_integer_kind(kind));
}

static inline bool nl_export_result(const NLSemanticContext *c, NLTypeId type)
{
    return type == nl_semantic_unit_type(c) || nl_export_scalar(c, type);
}

/* Returns NULL, or why the declaration is refused. */
static inline const char *nl_export_parameter(const NLSemanticContext *c,
                                              NLTypeId type, bool nonnull,
                                              bool cstr, NLExportParameter *out)
{
    const NLTypeEntry *t = &c->types[type - 1];
    const bool option = t->view.kind == NL_TYPE_SUM && t->option_target;
    *out = (NLExportParameter){.value = type, .count = 1, .nonnull = nonnull};
    if (option) {
        out->value = t->option_target;
        t = &c->types[t->option_target - 1];
    }
    if (nl_export_scalar(c, out->value)) {
        out->form = option ? NL_EXPORT_OPTIONAL_VALUE : NL_EXPORT_VALUE;
    } else if (t->view.kind == NL_TYPE_SPAN) {
        out->form = cstr ? NL_EXPORT_TEXT : NL_EXPORT_SPAN;
        out->value = t->view.target;
        out->writable = t->view.access == NL_ACCESS_WRITE;
    } else if (t->view.kind == NL_TYPE_REF && !t->view.is_exclusive &&
               !option) {
        out->form = NL_EXPORT_REFERENCE;
        out->value = t->view.target;
        out->writable = t->view.access == NL_ACCESS_WRITE;
        if (c->types[out->value - 1].foreign)
            out->form = NL_EXPORT_FOREIGN;
        if (nl_fixed_array_type(c, out->value)) {
            const NLSemanticTypeView array = c->types[out->value - 1].view;
            if (array.unknown_extent || !array.element_count)
                return "C cannot pass an Array without elements";
            out->value = array.target;
            out->count = array.element_count;
        }
    }
    if (out->form != NL_EXPORT_FOREIGN && !nl_export_scalar(c, out->value))
        return "C passes numbers, bool, byte, and spans, refs and fixed Arrays "
               "of them";
    const bool pointer = out->form != NL_EXPORT_VALUE;
    if (cstr && (out->form != NL_EXPORT_TEXT || out->writable ||
                 c->types[out->value - 1].view.kind != NL_TYPE_U8))
        return "cstr marks a span<read,u8> or an Option of it";
    if (nonnull && (option || !pointer))
        return "nonnull marks a ref or a span, not an Option or a value";
    if (pointer && !option && !nonnull)
        return "C can pass NULL here: use Option, or mark the parameter "
               "nonnull";
    return NULL;
}

/* A second C parameter carries the number of elements. */
static inline bool nl_export_counted(const NLExportParameter *p)
{
    return p->form == NL_EXPORT_SPAN;
}

static inline bool nl_export_length_name(const char *span, const char *other)
{
    const size_t length = strlen(span);
    return strncmp(other, span, length) == 0 &&
           strcmp(other + length, "_len") == 0;
}

static inline bool nl_export_function_name(const char *name)
{
    return name[0] != '_' && strncmp(name, "nl_", 3) != 0 &&
           strcmp(name, "main") != 0 && !NL_C_NAME_IN(nl_c_keywords, name) &&
           !NL_C_NAME_IN(nl_c_library_macros, name) &&
           !NL_C_NAME_IN(nl_c_library_types, name) &&
           !NL_C_NAME_IN(nl_c_library_functions, name);
}

/* A parameter that hides a type would change the declarations after it. */
static inline bool nl_export_parameter_name(const char *name)
{
    return !NL_C_NAME_IN(nl_c_keywords, name) &&
           !NL_C_NAME_IN(nl_c_library_macros, name) &&
           !NL_C_NAME_IN(nl_c_library_types, name);
}

#endif
