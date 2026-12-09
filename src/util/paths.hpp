#ifndef UTIL_PATHS_HPP
#define UTIL_PATHS_HPP

#include <string>

/* Walk upward from start_dir for a .git directory; else absolute(start_dir).
 * Used when no explicit project path was given (default cwd discovery). */
std::string find_project_dir(const std::string &start_dir);

/* Absolute, lexically normal path for an explicit -C / PROJECTDIR / Open… pick.
 * Does not walk to a parent .git (WorldMan projects often live inside another
 * repo). */
std::string absolute_project_dir(const std::string &dir);

/* Map LANG / LC_ALL / LC_MESSAGES to a suite variant: "default", "zh_CN", "ja".
 * Locale is just another variant; used when -l/--variant is unspecified. */
std::string suite_variant_from_env();

/* Resolve suite/<name>/<variant>/ under source, install prefix, or cwd. */
std::string resolve_suite_sop_dir(const std::string &suite, const std::string &variant,
                                  const std::string &source_root);

/* Explicit -S/--sop-dir wins; otherwise resolve suite + variant
 * (empty variant → locale from env). */
std::string resolve_sop_dir(const std::string &sop_dir_override, const std::string &suite,
                            const std::string &variant, const std::string &source_root);

std::string resolve_extension_bash_dir(const std::string &source_root);

/* Switch variant within the current suite (e.g. worldman default↔simple↔zh_CN). */
std::string resolve_suite_variant(const std::string &variant, const std::string &beside_sop_dir,
                                  const std::string &source_root);

std::string shell_single_quote(const std::string &value);

#endif /* UTIL_PATHS_HPP */
