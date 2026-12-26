#ifndef NEWLANG_C17_FOREIGN_INTERNAL_H
#define NEWLANG_C17_FOREIGN_INTERNAL_H

#include "export_internal.h"

/* The functions that C defines (section 31.2). The file with the bodies of the
 * unit declares one wrapper for each. Another file, which alone includes the
 * headers of the product, defines the wrappers with an ordinary call, so that
 * the C compiler compares the declaration of the source with that of C. */

/* A name of an external symbol. Two libraries of one program differ in it. */
static bool foreign_emit_symbol(FILE *stream, const char *kind,
                                const char *library, const char *name)
{
    if (fprintf(stream, "nl_%s_", kind) < 0)
        return false;
    for (const char *p = library; *p; ++p)
        if (fputc(*p == '-' || *p == '.' ? '_' : *p, stream) == EOF)
            return false;
    return fprintf(stream, "_%s", name) >= 0;
}

static bool foreign_emit_value_type(FILE *stream, const NLSemanticContext *c,
                                    NLTypeId type)
{
    const NLSemanticTypeKind kind = c->types[type - 1].view.kind;
    const NLIntegerType *const integer = nl_integer_kind(kind);
    return fputs(integer                ? integer->c_type
                 : kind == NL_TYPE_BOOL ? "_Bool"
                 : kind == NL_TYPE_UNIT ? "void"
                                        : "uint8_t",
                 stream) >= 0;
}

static const char *foreign_form(const NLSemanticContext *c, NLTypeId type,
                                NLExportParameter *form)
{
    const bool nonnull = c->types[type - 1].view.kind != NL_TYPE_SUM &&
                         !nl_export_scalar(c, type);
    return nl_export_parameter(c, type, nonnull, false, form);
}

static bool foreign_emit_wrapper(FILE *stream, const NLSemanticContext *c,
                                 const NLFunctionEntry *f, const char *library)
{
    if (!foreign_emit_value_type(stream, c, f->result) ||
        fputc(' ', stream) == EOF ||
        !foreign_emit_symbol(stream, "extern", library, f->name) ||
        fputs(f->count ? "(" : "(void", stream) < 0)
        return false;
    for (size_t i = 0; i < f->count; ++i) {
        NLExportParameter p;
        if (foreign_form(c, f->parameters[i], &p) ||
            fputs(i ? ", " : "", stream) < 0)
            return false;
        const bool pointer = p.form != NL_EXPORT_VALUE;
        if ((pointer && !p.writable && fputs("const ", stream) < 0) ||
            !(p.form == NL_EXPORT_FOREIGN
                  ? fputs("void", stream) >= 0
                  : foreign_emit_value_type(stream, c, p.value)) ||
            fprintf(stream, pointer ? " *nl_a%zu" : " nl_a%zu", i) < 0 ||
            (nl_export_counted(&p) &&
             fprintf(stream, ", size_t nl_n%zu", i) < 0))
            return false;
    }
    return fputc(')', stream) != EOF;
}

/* The wrapper's definition. Every conversion of the call is one that the
 * diagnostics of foreign_emit_file admit. */
static bool foreign_emit_call(FILE *stream, const NLSemanticContext *c,
                              const NLFunctionEntry *f, const char *library)
{
    const char *const name = f->body->foreign;
    char *text = NULL, *plain = NULL;
    size_t length = 0, plain_length = 0;
    FILE *const call = open_memstream(&text, &length);
    FILE *const other = open_memstream(&plain, &plain_length);
    /* Section 31.2 lets only an element of one byte differ in the sign, but a
     * diagnostic is on or off for a whole call. So the call is compared again
     * with the sign, where the pointers to bytes are pointers to void. That
     * also finds a missing const, which Clang does not name beside the sign. */
    bool again = false;
    if (!call || !other) {
        if (call)
            (void)fclose(call);
        if (other)
            (void)fclose(other);
        free(text);
        free(plain);
        return false;
    }
    fprintf(call, "%s(", name);
    fprintf(other, "%s(", name);
    bool ok = fputc('\n', stream) != EOF &&
              foreign_emit_wrapper(stream, c, f, library) &&
              fputs("\n{\n", stream) >= 0;
    for (size_t i = 0; ok && i < f->count; ++i) {
        NLExportParameter p;
        ok = !foreign_form(c, f->parameters[i], &p);
        if (ok && p.form == NL_EXPORT_FOREIGN)
            ok = fprintf(stream, "    %s%s *const nl_c%zu = nl_a%zu;\n",
                         p.writable ? "" : "const ",
                         nl_foreign_type_name(&c->types[p.value - 1]), i,
                         i) >= 0;
        const bool range =
            p.form != NL_EXPORT_VALUE && p.form != NL_EXPORT_FOREIGN;
        const bool byte = range && c->types[p.value - 1].view.size == 1;
        again |= range && !(byte && p.writable);
        FILE *const calls[] = {call, other};
        for (size_t k = 0; k < 2; ++k) {
            fprintf(calls[k], "%s%snl_%c%zu", i ? ", " : "",
                    !k || !byte  ? ""
                    : p.writable ? "(void *)"
                                 : "(const void *)",
                    p.form == NL_EXPORT_FOREIGN ? 'c' : 'a', i);
            if (nl_export_counted(&p))
                fprintf(calls[k], ", nl_n%zu", i);
        }
    }
    fputc(')', call);
    fputc(')', other);
    ok = !ferror(call) && !ferror(other) && ok;
    ok = fclose(call) == 0 && ok;
    ok = fclose(other) == 0 && ok && text && plain;
    const bool unit = f->result == nl_semantic_unit_type(c);
    ok = ok &&
         fprintf(stream,
                 "#ifndef %s\n"
                 "    _Static_assert(!(__builtin_types_compatible_p(__typeof__("
                 "%s), __typeof__(%s)(void)) &&\n"
                 "                     __builtin_types_compatible_p(__typeof__("
                 "%s), __typeof__(%s)(struct nl_none *))),\n"
                 "                   \"the C declaration of %s does not name "
                 "its parameters\");\n",
                 name, name, text, name, text, name) >= 0 &&
         fputs("#endif\n", stream) >= 0 &&
         (!again ||
          fprintf(stream,
                  "#pragma GCC diagnostic push\n"
                  "#pragma GCC diagnostic error \"-Wpointer-sign\"\n"
                  "    _Static_assert(sizeof(__typeof__(%s) *) != 0, \"\");\n"
                  "#pragma GCC diagnostic pop\n",
                  plain) >= 0) &&
         (!unit ||
          fprintf(stream,
                  "    _Static_assert(__builtin_types_compatible_p(__typeof__("
                  "%s), void),\n"
                  "                   \"%s returns a value in C, not unit\");"
                  "\n",
                  text, name) >= 0) &&
         fprintf(stream, "    %s%s;\n}\n", unit ? "" : "return ", text) >= 0;
    free(text);
    free(plain);
    return ok;
}

static bool foreign_emit_checks(FILE *stream)
{
    return fputs("\n/* A call of C can write a range only if no other argument "
                 "passes a part of it. */\n"
                 "static inline __attribute__((unused)) void\n"
                 "nl_extern_apart(const char *function, const char "
                 "*arguments,\n"
                 "                const void *a, size_t a_size, const void *b, "
                 "size_t b_size)\n"
                 "{\n"
                 "    const uintptr_t a_start = (uintptr_t)a, b_start = "
                 "(uintptr_t)b;\n"
                 "    if (a_size && b_size && a_start < b_start + b_size && "
                 "b_start < a_start + a_size) {\n"
                 "        fprintf(stderr, \"NewLang: %s: %s: the ranges "
                 "overlap\\n\", function,\n"
                 "                arguments);\n"
                 "        abort();\n"
                 "    }\n"
                 "}\n"
                 "/* The address of an empty range. */\n"
                 "static __attribute__((unused)) _Alignas(max_align_t) "
                 "unsigned char nl_extern_empty[1];\n",
                 stream) >= 0;
}

/* The body of nl_fn_<id> in the file of the unit. */
static bool copy_call_emit_foreign(FILE *stream, const NLSemanticContext *c,
                                   const CopyCallFunction *fn,
                                   const NLFunctionEntry *f,
                                   const CopyCallPlan *plan)
{
    NLExportParameter forms[NL_SEMANTIC_MAX_PARAMETERS];
    char *const *const names = f->body->parameter_names;
    for (size_t i = 0; i < f->count; ++i) {
        NLExportParameter *const p = &forms[i];
        const NLTypeId type = f->parameters[i];
        const size_t local = fn->first_formal + i;
        if (foreign_form(c, type, p))
            return false;
        if (p->form != NL_EXPORT_SPAN && p->form != NL_EXPORT_REFERENCE)
            continue;
        char span[160];
        (void)snprintf(span, sizeof(span), "nl_local_%zu", local);
        if (p->form == NL_EXPORT_SPAN && !p->nonnull) {
            char member[64];
            if (!c17_sum_member_name(&c->types[type - 1], 1, member,
                                     sizeof(member)))
                return false;
            (void)snprintf(span, sizeof(span), "nl_local_%zu.%s", local,
                           member);
        }
        if (p->form == NL_EXPORT_SPAN &&
            !(p->nonnull
                  ? fprintf(stream, "    const size_t nl_n%zu = %s.length;\n",
                            i, span)
                  : fprintf(stream,
                            "    const size_t nl_n%zu = nl_local_%zu.tag == 2 "
                            "? %s.length : 0;\n",
                            i, local, span)))
            return false;
        if (fprintf(stream, "    %s", p->writable ? "" : "const ") < 0 ||
            !foreign_emit_value_type(stream, c, p->value) ||
            fprintf(stream, " *const nl_p%zu = ", i) < 0)
            return false;
        if (p->form == NL_EXPORT_REFERENCE) {
            if (fprintf(stream,
                        nl_fixed_array_type(c, c->types[type - 1].view.target)
                            ? "nl_local_%zu->elements;\n"
                            : "nl_local_%zu;\n",
                        local) < 0)
                return false;
            continue;
        }
        if (!p->nonnull &&
            fprintf(stream, "nl_local_%zu.tag != 2 ? NULL : ", local) < 0)
            return false;
        if (fprintf(stream, "nl_n%zu ? %s.data : (%s", i, span,
                    p->writable ? "" : "const ") < 0 ||
            !foreign_emit_value_type(stream, c, p->value) ||
            fputs(" *)(void *)nl_extern_empty;\n", stream) < 0)
            return false;
    }
    for (size_t i = 0; i < f->count; ++i)
        for (size_t j = i + 1; j < f->count; ++j) {
            const NLExportParameter *const pair[] = {&forms[i], &forms[j]};
            const size_t at[] = {i, j};
            bool ranges = pair[0]->writable || pair[1]->writable;
            for (size_t k = 0; k < 2; ++k)
                ranges = ranges && pair[k]->form != NL_EXPORT_VALUE;
            if (!ranges)
                continue;
            if (fprintf(stream, "    nl_extern_apart(\"%s\", \"%s and %s\"",
                        f->name, names[i], names[j]) < 0)
                return false;
            /* The size of an object of C is not known, but it has a first
             * byte. */
            for (size_t k = 0; k < 2; ++k)
                if (pair[k]->form == NL_EXPORT_FOREIGN) {
                    if (fprintf(stream, ", nl_local_%zu, 1",
                                fn->first_formal + at[k]) < 0)
                        return false;
                } else if ((pair[k]->form == NL_EXPORT_SPAN
                                ? fprintf(stream,
                                          ", nl_p%zu, nl_n%zu * sizeof(", at[k],
                                          at[k])
                                : fprintf(stream, ", nl_p%zu, %zu * sizeof(",
                                          at[k], pair[k]->count)) < 0 ||
                           !foreign_emit_value_type(stream, c,
                                                    pair[k]->value) ||
                           fputc(')', stream) == EOF)
                    return false;
            if (fputs(");\n", stream) < 0)
                return false;
        }
    if (fputs(f->result == plan->unit ? "    " : "    return ", stream) < 0 ||
        !foreign_emit_symbol(stream, "extern", plan->library, f->name) ||
        fputc('(', stream) == EOF)
        return false;
    for (size_t i = 0; i < f->count; ++i) {
        const bool range = forms[i].form == NL_EXPORT_SPAN ||
                           forms[i].form == NL_EXPORT_REFERENCE;
        if (fprintf(stream, range ? "%snl_p%zu" : "%snl_local_%zu",
                    i ? ", " : "", range ? i : fn->first_formal + i) < 0 ||
            (nl_export_counted(&forms[i]) &&
             fprintf(stream, ", nl_n%zu", i) < 0))
            return false;
    }
    return fputs(");\n}\n\n", stream) >= 0;
}

#endif
