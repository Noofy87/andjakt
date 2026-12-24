// Registrerar jaktkärnan hos Godot. OpenXR-tillägget måste vara anmält innan Godot skapar sin OpenXR-session.
#include "godot_klass.h"
#include "xr.h"
#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

static jakt::JaktXR *s_xr = nullptr;

static void starta_modul(ModuleInitializationLevel niva) {
	if (niva == MODULE_INITIALIZATION_LEVEL_CORE) {
		GDREGISTER_CLASS(jakt::JaktXR);
		s_xr = memnew(jakt::JaktXR);
		s_xr->register_extension_wrapper();
	} else if (niva == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(jakt::Jaktkarna);
	}
}

static void avsluta_modul(ModuleInitializationLevel niva) {
	// Godots OpenXR-modul äger det anmälda tillägget och har redan stängt sin session här.
	(void)niva;
}

extern "C" {
GDExtensionBool GDE_EXPORT jaktkarna_start(GDExtensionInterfaceGetProcAddress p, GDExtensionClassLibraryPtr lib, GDExtensionInitialization *r) {
	GDExtensionBinding::InitObject o(p, lib, r);
	o.register_initializer(starta_modul);
	o.register_terminator(avsluta_modul);
	o.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return o.init();
}
}
