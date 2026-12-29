// The game's script engine (gameswf_action, gameswf_string, gameswf_timers) for
// blood/checks/parts/flash_script.py: runs the scripts of a case file on clips that answer by rule
// and prints every call a script makes of the game and every value it leaves behind.
// blood/checks/programs/check_flash_script/inside.blood is the other side, line for line.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <unistd.h>

// The engine's sources see this instead of the C library's: the text of an object holds its memory
// address. Here it holds how many objects had been turned into text before it, which both sides know.
static int text_with_order(char* out, size_t size, const char* format, ...)
{
	static std::map<size_t, int> objects, functions;
	va_list all;
	va_start(all, format);
	int n;
	if (strstr(format, "0x%zX"))
	{
		std::map<size_t, int>& seen = strstr(format, "as_function") ? functions : objects;
		const size_t at = strstr(format, "c_function") ? 0 : va_arg(all, size_t);
		const int next = (int) seen.size() + 1;
		n = snprintf(out, size, format, at ? (size_t) seen.insert({ at, next }).first->second : (size_t) 0);
	}
	else n = vsnprintf(out, size, format, all);
	va_end(all);
	return n;
}
// The engine stops on a number asked of an object that has no text, which half of all random scripts
// do somewhere. The port answers 0; so does this, so that the rest of such a script is compared too.
static double number_or_nothing(const char* text) { return text ? atof(text) : 0.0; }
// A place outside a list ends the script: the engine would read or write beyond the list's memory.
#include "base/tu_config.h"
#include "base/utility.h"
#include "base/hash_capacity.h"
#undef assert
#define assert(x) ((x) ? (void) 0 : _exit(9))
#include "base/container.h"
#undef assert
#include <cassert>
// The same for a search that starts outside the text; both searches of a member function have the text
// at hand as `text`.
static const char* find_inside(const char* text, const char* from, const char* what)
{
	if (from < text || from > text + strlen(text)) _exit(9);
	return strstr(from, what);
}
#undef _snprintf
#define _snprintf text_with_order
#define atof number_or_nothing
#include "gameswf/gameswf_action.cpp"
#define strstr(from, what) find_inside(text, from, what)
#include "gameswf/gameswf_string.cpp"
#undef strstr
#include "gameswf/gameswf_timers.cpp"
#undef _snprintf
#undef atof

#include "base/tu_file.h"
#include "gameswf/gameswf_stream.h"

#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <sys/resource.h>
#include <sys/time.h>
#include <sys/wait.h>

// A value the engine never set reads as zero, the port's choice, and freed memory is never used
// again, so what a script does with a dead object does not depend on the allocator.
void* operator new(size_t n) { return calloc(1, n ? n : 1); }
void* operator new[](size_t n) { return calloc(1, n ? n : 1); }
void operator delete(void*) noexcept {}
void operator delete[](void*) noexcept {}
void operator delete(void*, size_t) noexcept {}
void operator delete[](void*, size_t) noexcept {}
namespace swiffplayer { namespace mem {
void* tuMalloc(unsigned n) { return calloc(1, n ? n : 1); }
void* tuRealloc(void* p, unsigned n, unsigned old)
{
	void* made = calloc(1, n ? n : 1);
	if (p) memcpy(made, p, n < old ? n : old);
	return made;
}
void tuFree(void*) {}
} }
// The engine frees an object while it still reads a member of it, as in `[1, 2].length`. Such a
// script is compared as if the dead object were whole: linked with --wrap, nothing is freed unless a
// case asks for it.
static bool frees = false;
extern "C" void __real__ZNK7gameswf11ref_counted8drop_refEv(const gameswf::ref_counted*);
extern "C" void __wrap__ZNK7gameswf11ref_counted8drop_refEv(const gameswf::ref_counted* o)
{
	if (frees) __real__ZNK7gameswf11ref_counted8drop_refEv(o);
}
// Cutting a text to a length below -1 writes in front of the text's own memory. -1 only ends it, but
// leaves one of 15 bytes or more without its end mark, so the engine reads on into other memory.
extern "C" void __real__ZN9tu_string6resizeEi(tu_string*, int);
extern "C" void __wrap__ZN9tu_string6resizeEi(tu_string* t, int size)
{
	if (size < -1 || (size == -1 && t->length() >= 15)) _exit(9);
	__real__ZN9tu_string6resizeEi(t, size);
}
namespace tu_timer { uint64 get_profile_ticks() { return 0; } }
namespace gameswf {
void xml_new(const fn_call&) { fprintf(stderr, "a script made an XML object\n"); _exit(9); }
void xmlnode_new(const fn_call&) { fprintf(stderr, "a script made an XMLNode object\n"); _exit(9); }
}

using namespace gameswf;

static std::string out;
static bool lively = false;
static int answers = 0;

static std::string spell(const char* t)
{
	std::string s;
	for (; t && *t; ++t)
	{
		const unsigned char c = (unsigned char) *t;
		char b[8];
		if (c > 32 && c < 127 && !strchr("%'=,;(){}[]", c)) s += (char) c;
		else { snprintf(b, sizeof b, "%%%02x", c); s += b; }
	}
	return s;
}

static std::string bits(double v)
{
	char b[32];
	if (v != v) return "nan";
	unsigned long long u;
	memcpy(&u, &v, 8);
	snprintf(b, sizeof b, "%llx", u);
	return b;
}

static std::string whole_text(long long v) { return std::to_string(v); }

struct test_clip;
static std::vector<test_clip*> clips;
static std::vector<action_buffer*> buffers;

static int buffer_place(action_buffer* b)
{
	for (size_t i = 0; i < buffers.size(); ++i) if (buffers[i] == b) return (int) i;
	return -1;
}

static int clip_place(as_object_interface* o);

static char kind_letter(as_object_interface* o)
{
	if (clip_place(o) >= 0) return 'M';
	if (dynamic_cast<as_array_object*>(o)) return 'L';
	if (dynamic_cast<tu_string_as_object*>(o)) return 'W';
	if (dynamic_cast<boolean_object*>(o)) return 'B';
	if (dynamic_cast<number_object*>(o)) return 'N';
	if (dynamic_cast<function_properties*>(o)) return 'S';
	if (dynamic_cast<as_color*>(o)) return 'P';
	return 'O';
}

// A value in a call: without the identity of an object, which the lists at the end show.
static std::string brief(const as_value& v)
{
	switch (v.get_type())
	{
	case as_value::UNDEFINED: return "u";
	case as_value::NULLTYPE: return "z";
	case as_value::BOOLEAN: return v.m_boolean_value ? "true" : "false";
	case as_value::STRING: return "'" + spell(v.m_string_value.c_str()) + "'";
	case as_value::NUMBER: return bits(v.m_number_value);
	case as_value::OBJECT:
		if (!v.m_object_value) return "nothing";
		if (clip_place(v.m_object_value) >= 0) return "M" + whole_text(clip_place(v.m_object_value));
		return std::string(1, kind_letter(v.m_object_value));
	case as_value::C_FUNCTION: return "native";
	case as_value::AS_FUNCTION:
		if (!v.m_as_function_value) return "nofunction";
		return "f" + whole_text(buffer_place(v.m_as_function_value->m_action_buffer)) + ":"
			+ whole_text(v.m_as_function_value->m_start_pc);
	}
	return "?";
}

static void line(const std::string& s) { out += s; out += '\n'; }

static void log_callback(bool, const char* message)
{
	std::string s = message ? message : "";
	while (!s.empty() && s.back() == '\n') s.pop_back();
	line("log " + spell(s.c_str()));
}

static unsigned name_number(const char* t)
{
	unsigned h = 7;
	for (; *t; ++t) h = h * 31 + (unsigned char) tolower(*t);
	return h >> 3;
}

static void game_method(const fn_call& fn);

// The root's movie: it has every exported name a script asks for, and shows which class each got.
struct test_symbol : public character_def
{
	character_def* cast_to_character_def() override { return this; }
	rect get_bound_copy() const override { return rect(); }
};
struct test_movie : public movie_definition_sub
{
	std::vector<std::pair<std::string, test_symbol*>> symbols;
	array<execute_tag*> none;
	smart_ptr<resource> get_exported_resource(const tu_string& name) override
	{
		line("export '" + spell(name.c_str()) + "'");
		for (auto& x : symbols) if (x.first == name.c_str()) return smart_ptr<resource>(x.second);
		symbols.push_back({ name.c_str(), new test_symbol });
		return smart_ptr<resource>(symbols.back().second);
	}
	int get_version() const override { return 7; }
	float get_width_pixels() const override { return 0; }
	float get_height_pixels() const override { return 0; }
	int get_frame_count() const override { return 0; }
	float get_frame_rate() const override { return 0; }
	movie_interface* create_instance() override { return NULL; }
	void output_cached_data(tu_file*, const cache_options&) override {}
	void input_cached_data(tu_file*) override {}
	void generate_font_bitmaps() override {}
	void resolve_import(const char*, movie_definition*) override {}
	void visit_imported_movies(import_visitor*) override {}
	const array<execute_tag*>& get_playlist(int) override { return none; }
	const array<execute_tag*>* get_init_actions(int) override { return NULL; }
	bool get_export_name(int, tu_string*) override { return false; }
	character_def* get_character_def(int) override { return NULL; }
	bool get_labeled_frame(const char*, int*) override { return false; }
	int get_loading_frame() const override { return 0; }
	void add_character(int, character_def*) override {}
	void add_font(int, font*) override {}
	font* get_font(int) override { return NULL; }
	void add_execute_tag(execute_tag*) override {}
	void add_init_action(execute_tag*) override {}
	void add_frame_name(const char*) override {}
	void set_jpeg_loader(jpeg::input*) override {}
	jpeg::input* get_jpeg_loader() override { return NULL; }
	bitmap_character_def* get_bitmap_character(int) override { return NULL; }
	void add_bitmap_character(int, bitmap_character_def*) override {}
	sound_sample* get_sound_sample(int) override { return NULL; }
	void add_sound_sample(int, sound_sample*) override {}
	void export_resource(int, const tu_string&, resource*) override {}
	void add_import(const char*, int, const char*) override {}
	void add_bitmap_info(bitmap_info*) override {}
	int get_bitmap_info_count() const override { return 0; }
	bitmap_info* get_bitmap_info(int) const override { return NULL; }
	create_bitmaps_flag get_create_bitmaps() const override { return DO_NOT_LOAD_BITMAPS; }
	create_font_shapes_flag get_create_font_shapes() const override { return DO_NOT_LOAD_FONT_SHAPES; }
};
static test_movie* the_movie()
{
	static test_movie* one = new test_movie;
	return one;
}

struct test_clip : public character
{
	as_environment env;
	std::vector<std::pair<std::string, test_clip*>> kids;
	bool game;	// stands for the functions the game offers

	test_clip(movie* parent, int id) : character(parent, id), game(false)
	{
		env.set_target(this);
		add_ref();
		clips.push_back(this);
	}
	void say(const std::string& s) const { line("M" + whole_text(clip_place(const_cast<test_clip*>(this))) + " " + s); }
	test_clip* kid(const char* name, bool make)
	{
		for (auto& k : kids) if (!strcasecmp(k.first.c_str(), name)) return k.second;
		if (!make) return NULL;
		test_clip* made = new test_clip(this, 1);
		made->game = game;
		kids.push_back({ name, made });
		return made;
	}

	rect get_bound_copy() const override { return rect(); }
	as_environment* get_action_environment() override { return &env; }
	movie* get_root_movie() override { return clips[0]; }
	movie_definition* get_movie_definition() override { return the_movie(); }
	movie_interface* get_root_interface() override { return NULL; }
	matrix get_world_matrix() const override { return matrix::identity; }

	bool get_member(const tu_stringi& name, as_value* v) override
	{
		say("get '" + spell(name.c_str()) + "'");
		if (env.get_member(name, v)) return true;
		if (test_clip* k = kid(name.c_str(), false)) { v->set_as_object_interface(k); return true; }
		const char* t = name.c_str();
		// Classes and the game's functions are found further out than any clip.
		if (!lively || (!game && ((t[0] >= 'A' && t[0] <= 'Z') || !strcasecmp(t, "dice") || !strcasecmp(t, "math")))) return false;
		const unsigned h = name_number(t);
		if (game)
		{
			// The game's packages are in small letters, its functions have a capital in the middle.
			bool capital = false;
			for (const char* c = t; *c; ++c) if (*c >= 'A' && *c <= 'Z') capital = true;
			if (t[0] >= 'a' && t[0] <= 'z' && capital) v->set_as_c_function_ptr(game_method);
			else v->set_as_object_interface(kid(t, true));
			return true;
		}
		if (t[0] == '_') { v->set_double(h % 7 * 0.5); return true; }
		switch (h % 6)
		{
		case 0: return false;
		case 1: v->set_double(h % 11); return true;
		case 2: v->set_string("kept"); return true;
		case 3: v->set_as_c_function_ptr(game_method); return true;
		default: v->set_as_object_interface(kid(t, true)); return true;
		}
	}
	void set_member(const tu_stringi& name, const as_value& v) override
	{
		say("set '" + spell(name.c_str()) + "' " + brief(v));
		env.set_member(name, v);
	}
	movie* get_relative_target(const tu_string& name) override
	{
		say("child '" + spell(name.c_str()) + "'");
		if (name == "." || name == "this") return this;
		if (name == "..") return m_parent;
		if (name == "_level0" || name == "_root") return clips[0];
		return kid(name.c_str(), false);
	}
	void enumerate(as_environment* e)
	{
		say("enumerate");
		for (stringi_hash<as_value>::const_iterator it = env.m_variables.begin(); it != env.m_variables.end(); ++it)
			e->push(as_value(it.get_key().c_str()));
	}
	int get_current_frame() const override { say("frame"); return 4; }
	void goto_frame(int n) override { say("goto " + whole_text(n)); }
	void apply_goto_frame(int n) override { say("apply " + whole_text(n)); }
	bool goto_labeled_frame(const char* t) override { say("label '" + spell(t) + "'"); return true; }
	void queue_goto_labeled_frame(const char* t) override { say("queue '" + spell(t) + "'"); }
	void set_play_state(play_state s) override { say(s == PLAY ? "play" : "stop"); }
	void call_frame_actions(const as_value& v) override { say("callframe " + brief(v)); }
	void clone_display_object(const tu_string& a, const tu_string& b, Uint16 depth) override
	{
		say("clone '" + spell(a.c_str()) + "' '" + spell(b.c_str()) + "' " + whole_text(depth));
	}
	void remove_display_object(const tu_string& a) override { say("remove '" + spell(a.c_str()) + "'"); }
	void get_mouse_state(int* x, int* y, int* b) override { *x = 3; *y = 5; *b = 0; }
	void set_drag_state(const drag_state& st) override
	{
		std::string s = "drag M" + whole_text(clip_place(st.m_character)) + (st.m_lock_center ? " center" : " free");
		if (st.m_bound)
			for (float v : { st.m_bound_x0, st.m_bound_y0, st.m_bound_x1, st.m_bound_y1 }) s += " " + bits(v);
		say(s);
	}
	void stop_drag() override { say("undrag"); }
	float get_timer() const override { say("timer"); return 1.2345f; }
	void set_cxform(const cxform& cx) override
	{
		say("tint " + bits(cx.m_[0][1]) + " " + bits(cx.m_[1][1]) + " " + bits(cx.m_[2][1]));
	}
};

static int clip_place(as_object_interface* o)
{
	for (size_t i = 0; i < clips.size(); ++i) if (static_cast<as_object_interface*>(clips[i]) == o) return (int) i;
	return -1;
}

static std::string brief_arguments(const fn_call& fn)
{
	std::string s;
	for (int i = 0; i < fn.nargs && i < 1000; ++i) s += (i ? "," : "") + brief(fn.arg(i));
	return s;
}

static void game_method(const fn_call& fn)
{
	line("method (" + brief_arguments(fn) + ")");
	switch (answers++ % 6)
	{
	case 0: break;
	case 1: fn.result->set_double(answers); break;
	case 2: fn.result->set_bool(true); break;
	case 3: fn.result->set_string("said"); break;
	case 4: fn.result->set_as_object_interface(clips[0]->kid("made", true)); break;
	case 5:
	{
		as_object* rows = create_array_object();
		for (int i = 0; i < 3; ++i)
		{
			as_object* row = create_array_object();
			as_object* fields = new as_object;
			fields->set_member("id", as_value(i));
			array_object_push(row, as_value(fields));
			array_object_push(row, as_value("cell"));
			array_object_push(rows, as_value(row));
		}
		fn.result->set_as_object_interface(rows);
		break;
	}
	}
}

static void test_say(const fn_call& fn)
{
	std::string s;
	for (int i = 0; i < fn.nargs && i < 1000; ++i)
	{
		const as_value v = fn.arg(i);
		s += " " + brief(v) + "/'" + spell(v.to_string()) + "'/" + bits(v.to_number()) + (v.to_bool() ? "/true" : "/false");
	}
	line("say" + s);
	if (fn.nargs > 0) *fn.result = fn.arg(0);
}

static void test_call(const fn_call& fn)
{
	if (fn.nargs < 2) return;
	fn.env->push_val(fn.arg(1));
	fn.env->push_val(fn.arg(0));
	as_object_interface* on = fn.arg(1).get_type() == as_value::OBJECT ? fn.arg(1).m_object_value : NULL;
	*fn.result = call_method(fn.arg(0), fn.env, on, 2, fn.env->get_top_index());
	fn.env->drop(2);
}

// Names the object it is called on by the "id" the script gave it.
static void test_told(const fn_call& fn)
{
	as_value id;
	if (fn.this_ptr) fn.this_ptr->get_member("id", &id);
	line("told " + brief(id));
}

static unsigned short key_state(int code) { line("key " + whole_text(code)); return 0x8001; }

static void command(movie_interface*, const char* what, const char* argument)
{
	line("command '" + spell(what) + "' '" + spell(argument) + "'");
}

// Everything the scripts left, objects in the order they are met.
struct listing
{
	std::map<const void*, int> places;
	std::vector<as_value> waiting;
	std::map<as_c_function_ptr, int> natives;

	std::string native(as_c_function_ptr f)
	{
		if (!natives.count(f)) { int n = (int) natives.size(); natives[f] = n; }
		return "c" + whole_text(natives[f]);
	}
	std::string object(as_object_interface* o)
	{
		if (!o) return "nothing";
		if (clip_place(o) >= 0) return "M" + whole_text(clip_place(o));
		if (!places.count(o)) { int n = (int) places.size(); places[o] = n; waiting.push_back(as_value(o)); }
		return std::string(1, kind_letter(o)) + whole_text(places[o]);
	}
	std::string function(as_as_function* f)
	{
		if (!f) return "nofunction";
		if (!places.count(f)) { int n = (int) places.size(); places[f] = n; waiting.push_back(as_value(f)); }
		return "F" + whole_text(places[f]);
	}
	std::string value(const as_value& v)
	{
		if (v.get_type() == as_value::OBJECT) return object(v.m_object_value);
		if (v.get_type() == as_value::C_FUNCTION) return native(v.m_c_function_value);
		if (v.get_type() == as_value::AS_FUNCTION) return function(v.m_as_function_value);
		return brief(v);
	}
	void show(as_object* o, const std::string& name)
	{
		std::string s = name;
		if (as_array_object* a = dynamic_cast<as_array_object*>(o))
		{
			s += " [";
			for (int i = 0; i < a->m_elements.size(); ++i) s += (i ? "," : "") + value(a->m_elements[i]);
			s += "]";
		}
		if (tu_string_as_object* t = dynamic_cast<tu_string_as_object*>(o))
		{
			s += " '" + spell(t->m_string.c_str()) + "' wide";
			for (int i = 0; i + 1 < t->m_wide.size(); ++i) s += " " + whole_text(t->m_wide[i]);
		}
		if (boolean_object* b = dynamic_cast<boolean_object*>(o)) s += b->m_value ? " true" : " false";
		if (number_object* n = dynamic_cast<number_object*>(o)) s += " " + bits(n->m_value);
		if (as_color* c = dynamic_cast<as_color*>(o)) s += " " + whole_text(c->m_rgb) + " " + object(c->m_target.get_ptr());
		s += " (" + object(o->m_instance_prototype);
		s += "," + object(o->m_prototype);
		s += "," + function(o->m_constructor.get_ptr()) + ")";
		for (stringi_hash<as_member>::const_iterator it = o->m_members.begin(); it != o->m_members.end(); ++it)
			s += " " + spell(it.get_key().c_str()) + "=" + value(it.get_value().m_value);
		for (stringi_hash<as_object::property_accessors>::const_iterator it = o->m_accessors.begin(); it != o->m_accessors.end(); ++it)
		{
			s += " " + spell(it.get_key().c_str()) + "={" + function(it.get_value().getter);
			s += "," + function(it.get_value().setter) + "}";
		}
		line(s);
	}
	void show(as_as_function* f, const std::string& name)
	{
		std::string s = name + " " + whole_text(buffer_place(f->m_action_buffer)) + ":" + whole_text(f->m_start_pc) + "+"
			+ whole_text(f->m_length) + (f->m_is_function2 ? " registers " : " ") + whole_text(f->m_function2_flags);
		for (int i = 0; i < f->m_args.size(); ++i)
			s += " " + whole_text(f->m_args[i].m_register) + ":" + spell(f->m_args[i].m_name.c_str());
		s += " " + object(f->m_properties);
		line(s);
	}
	void all()
	{
		for (size_t i = 0; i < clips.size(); ++i)
		{
			as_environment& e = clips[i]->env;
			std::string s = "M" + whole_text(i) + " stack";
			for (int k = 0; k < e.m_stack.size(); ++k) s += " " + value(e.m_stack[k]);
			s += " registers";
			for (int k = 0; k < e.m_registers.size(); ++k)
				if (e.m_registers[k].get_type() != as_value::UNDEFINED) s += " " + whole_text(k) + "=" + value(e.m_registers[k]);
			s += " locals";
			for (int k = 0; k < e.m_local_frames.size(); ++k)
				s += " " + spell(e.m_local_frames[k].m_name.c_str()) + "=" + value(e.m_local_frames[k].m_value);
			s += " this " + object(e.m_this_object);
			s += " super " + function(e.m_super_ctor) + " on M" + whole_text(clip_place(e.m_target));
			for (stringi_hash<as_value>::const_iterator it = e.m_variables.begin(); it != e.m_variables.end(); ++it)
				s += " " + spell(it.get_key().c_str()) + "=" + value(it.get_value());
			line(s);
		}
		std::string s = "modules";
		for (stringi_hash<as_value>::const_iterator it = s_modules.begin(); it != s_modules.end(); ++it)
			s += " " + spell(it.get_key().c_str()) + "=" + value(it.get_value());
		line(s);
		s = "exports";
		for (auto& x : the_movie()->symbols) s += " " + spell(x.first.c_str()) + "=" + function(x.second->m_registered_class);
		line(s);
		for (size_t i = 0; i < waiting.size(); ++i)
		{
			const as_value v = waiting[i];
			if (v.get_type() == as_value::OBJECT)
			{
				as_object* o = v.m_object_value->cast_to_as_object();
				const std::string name = object(v.m_object_value);
				if (o) show(o, name); else line(name + " other");
			}
			else show(v.m_as_function_value, function(v.m_as_function_value));
		}
		line("next timer " + whole_text(s_next_interval) + " timers " + whole_text(s_intervals.size()));
	}
};

static void run(int clip, const std::string& hex)
{
	std::vector<unsigned char> bytes;
	for (size_t i = 0; i + 1 < hex.size(); i += 2) bytes.push_back((unsigned char) strtol(hex.substr(i, 2).c_str(), NULL, 16));
	// A broken length reads past the script: zero bytes there, as in the port.
	bytes.resize(bytes.size() + 66000);
	tu_file file(tu_file::memory_buffer, (int) bytes.size(), bytes.data());
	gameswf::stream in(&file);
	action_buffer* b = new action_buffer;
	b->read(&in);
	buffers.push_back(b);
	b->execute(clips[clip]->get_action_environment());
}

// Every function the scripts left, called on the object that holds it.
static void collect(std::vector<std::pair<as_value, as_object_interface*>>& found)
{
	listing l;
	std::string kept;
	kept.swap(out);
	l.all();
	out.swap(kept);
	std::map<const void*, as_object_interface*> holder;
	for (const as_value& v : l.waiting)
		if (v.get_type() == as_value::OBJECT)
			if (as_object* o = v.m_object_value->cast_to_as_object())
				for (stringi_hash<as_member>::const_iterator it = o->m_members.begin(); it != o->m_members.end(); ++it)
					if (it.get_value().m_value.get_type() == as_value::AS_FUNCTION)
						holder.insert({ it.get_value().m_value.m_as_function_value, o });
	for (const as_value& v : l.waiting)
		if (v.get_type() == as_value::AS_FUNCTION)
		{
			auto h = holder.find(v.m_as_function_value);
			found.push_back({ v, h == holder.end() ? clips[0] : h->second });
		}
}

static void call_one(const std::pair<as_value, as_object_interface*>& f, int n)
{
	as_environment* e = clips[0]->get_action_environment();
	line("call " + whole_text(n));
	s_call_super = NULL;
	e->push_val(as_value(clips[0]));
	e->push_val(as_value("text"));
	e->push_val(as_value(double(n % 5)));
	const as_value v = call_method(f.first, e, f.second, 3, e->get_top_index());
	e->drop(3);
	line("gave " + brief(v));
}

// Tries a step in a copy of this process first: a step the engine crashes on, or that never ends,
// is left out on both sides and counted.
// Its time counts only while it runs, so a busy computer leaves out the same steps.
template<class F> static bool survives(F step, int milliseconds)
{
	fflush(stdout);
	const pid_t child = fork();
	if (child == 0)
	{
		if (!freopen("/dev/null", "w", stderr)) _exit(8);
		const itimerval most = { {}, { milliseconds / 1000, milliseconds % 1000 * 1000 } };
		setitimer(ITIMER_PROF, &most, NULL);
		step();
		_exit(out.size() > (64u << 20) ? 7 : 0);
	}
	int status = 0;
	waitpid(child, &status, 0);
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void start(bool with_answers)
{
	lively = with_answers;
	register_log_callback(log_callback);
	register_fscommand_callback(command);
	set_async_key_state_callback(key_state);
	action_init();
	test_clip* root = new test_clip(NULL, -1);
	set_global_root_movie(root);
	root->kid("k1", true)->kid("k2", true);
	as_environment& e = root->env;
	e.set_member("say", as_value(test_say));
	e.set_member("invoke", as_value(test_call));
	e.set_member("told", as_value(test_told));
	e.set_member("setInterval", as_value(timer_setinterval));
	e.set_member("clearInterval", as_value(timer_clearinterval));
	if (lively)
	{
		test_clip* game = new test_clip(root, 1);
		game->game = true;
		set_global_member("dice", as_value(game));
	}
}

static void step(const std::string& what)
{
	std::istringstream in(what);
	std::string word;
	in >> word;
	if (word == "run") { int clip; std::string hex; in >> clip >> hex; run(clip, hex); }
	else if (word == "tick") { float t; in >> t; line("tick"); update_intervals(t); }
	else if (word == "key") { int code, down; in >> code >> down; line("press"); notify_key_event((key::code) code, down != 0); }
	else if (word == "dump") { listing l; l.all(); }
}

int main(int, char** argv)
{
	std::ifstream in(argv[1]);
	std::string text;
	while (std::getline(in, text))
	{
		std::istringstream head(text);
		std::string word, name, mode;
		head >> word >> name >> mode;
		std::vector<std::string> steps;
		while (std::getline(in, text) && text != "end") steps.push_back(text);
		printf("case %s\n", name.c_str());
		fflush(stdout);
		const pid_t child = fork();
		if (child == 0)
		{
			const rlimit most = { 1ul << 30, 1ul << 30 };
			setrlimit(RLIMIT_AS, &most);
			start(mode != "bare" && mode != "drops");
			frees = mode == "drops";
			if (mode == "movie")
			{
				for (size_t i = 0; i < steps.size(); ++i)
				{
					if (steps[i] == "calls")
					{
						std::vector<std::pair<as_value, as_object_interface*>> found;
						collect(found);
						for (size_t k = 0; k < found.size(); ++k)
						{
							if (survives([&] { call_one(found[k], (int) k); }, 200)) call_one(found[k], (int) k);
							else printf("skip call %zu\n", k);
						}
					}
					else if (survives([&] { step(steps[i]); }, 1000)) step(steps[i]);
					else printf("skip step %zu\n", i);
				}
			}
			else
			{
				alarm(2);
				for (const std::string& s : steps) step(s);
			}
			alarm(0);
			fwrite(out.data(), 1, out.size(), stdout);
			fflush(stdout);
			_exit(0);
		}
		int status = 0;
		waitpid(child, &status, 0);
		if (WIFSIGNALED(status)) printf(WTERMSIG(status) == SIGALRM || WTERMSIG(status) == SIGPROF ? "endless\n" : "crash\n");
		else if (WEXITSTATUS(status) != 0) printf("refused\n");
		printf("done\n");
		fflush(stdout);
	}
	return 0;
}
