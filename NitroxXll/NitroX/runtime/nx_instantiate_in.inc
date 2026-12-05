// Explicit instantiations of the nx_host.h contract, for one ABI.
//
// Included once per ABI with NX_ABI set to its name, because the lists in
// nx_instantiations.gen.h are X-macros over types and the ABI is the other
// axis. Writing the two passes out by hand instead would duplicate every
// line below, and the copy that got missed would fail to link with a mangled
// template name.
//
// This is a .inc rather than a .h on purpose: it has no include guard and is
// meant to be included more than once.

#if !defined(NX_ABI)
#error "define NX_ABI to the ABI to instantiate before including this file"
#endif

// The two non-template members.
template std::string nx::In<nx::NX_ABI>::text(nx::NX_ABI::Text) const;
template bool nx::In<nx::NX_ABI>::try_text(nx::NX_ABI::Oper, std::string&, unsigned,
											   const std::string&) const;

#define NX_DO(T) \
	template T nx::In<nx::NX_ABI>::scalar<T>(nx::NX_ABI::Oper, const char*, unsigned, T) const;
NX_IN_SCALARS(NX_DO)
#undef NX_DO

#define NX_DO(T)                                                             \
	template std::optional<T> nx::In<nx::NX_ABI>::opt_scalar<T>(             \
		nx::NX_ABI::Oper, const char*, unsigned) const;
NX_IN_OPT_SCALARS(NX_DO)
#undef NX_DO

#define NX_DO(T) \
	template bool nx::In<nx::NX_ABI>::try_scalar<T>(nx::NX_ABI::Oper, T&, unsigned, T) const;
NX_IN_TRY_SCALARS(NX_DO)
#undef NX_DO

#define NX_DO(T)                                                             \
	template std::vector<T> nx::In<nx::NX_ABI>::vector<T>(                   \
		nx::NX_ABI::Oper, const char*, unsigned) const;
NX_IN_VECTORS(NX_DO)
#undef NX_DO

#define NX_DO(T)                                                             \
	template bool nx::In<nx::NX_ABI>::try_vector<T>(nx::NX_ABI::Oper,        \
													std::vector<T>&) const;
NX_IN_TRY_VECTORS(NX_DO)
#undef NX_DO

#define NX_DO(T)                                                             \
	template nx::Matrix<T> nx::In<nx::NX_ABI>::matrix<T>(                    \
		nx::NX_ABI::Oper, const char*, unsigned) const;
NX_IN_MATRICES(NX_DO)
#undef NX_DO

#define NX_DO(T)                                                             \
	template nx::NxHandle<T> nx::In<nx::NX_ABI>::handle<T>(                  \
		nx::NX_ABI::Text, const char*) const;
NX_IN_HANDLES(NX_DO)
#undef NX_DO

#define NX_DO(T)                                                             \
	template const nx::NxHandle<T>* nx::In<nx::NX_ABI>::opt_handle<T>(       \
		nx::NX_ABI::Oper, const char*) const;
NX_IN_OPT_HANDLES(NX_DO)
#undef NX_DO

#define NX_DO(T)                                                             \
	template bool nx::In<nx::NX_ABI>::try_handle<T>(                         \
		nx::NX_ABI::Oper, nx::NxHandle<T>&, const char*) const;
NX_IN_TRY_HANDLES(NX_DO)
#undef NX_DO

// Out has no type axis, so the whole class goes at once.
template class nx::Out<nx::NX_ABI>;
