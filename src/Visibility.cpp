#include "Visibility.h"

namespace CCC::Visibility
{
	namespace
	{
		// Starfield 1.16.244: NiAVObject's "app culled" (hidden) flag and the virtual that
		// sets it. Calling the virtual rather than flipping the bit lets the engine update
		// its render state too. Slot from Player Camera During Dialogue by rrrafau (GPL-3.0).
		constexpr std::size_t   kSetAppCulledVtableIndex = 61;
		constexpr std::uint64_t kAppCulledBit = 0x1;

		constexpr std::array kHeadNodes{ "C_Head", "C_Neck", "C_Neck1", "Head", "NPC Head [Head]" };

		struct Changed
		{
			RE::NiAVObject* object;
			bool            wasCulled;
		};
		std::vector<Changed> g_changed;
		std::mutex           g_mutex;  // called from the dialogue camera hook and the main thread
		bool                 g_loggedOnce = false;

		bool IsCulled(RE::NiAVObject* a_obj)
		{
			return (std::atomic_ref<std::uint64_t>(a_obj->flags).load(std::memory_order_acquire) & kAppCulledBit) != 0;
		}

		void SetCulled(RE::NiAVObject* a_obj, bool a_culled)
		{
			using SetAppCulled_t = void (*)(RE::NiAVObject*, bool);
			auto** vtbl = *reinterpret_cast<void***>(a_obj);
			reinterpret_cast<SetAppCulled_t>(vtbl[kSetAppCulledVtableIndex])(a_obj, a_culled);
		}

		void Reveal(RE::NiAVObject* a_obj, std::string_view a_what)
		{
			if (!a_obj || !IsCulled(a_obj)) {
				return;
			}
			const bool known = std::ranges::any_of(g_changed, [&](const Changed& c) { return c.object == a_obj; });
			if (!known) {
				g_changed.push_back({ a_obj, true });
				if (!g_loggedOnce) {
					REX::INFO("Revealing hidden player {}", a_what);
				}
			}
			SetCulled(a_obj, false);
		}

		// 1.1.3: the class an object is (from its run-time type information), "" if unreadable.
		// Plain function: no C++ objects, so the guard can catch a bad read.
		const char* ClassOf(const void* a_obj)
		{
			if (!a_obj) {
				return "";
			}
			__try {
				const auto* vtbl = *reinterpret_cast<const std::uintptr_t* const*>(a_obj);
				const auto* col = reinterpret_cast<const std::uint32_t*>(vtbl[-1]);
				if (col[0] != 1) {
					return "";
				}
				const auto imageBase = reinterpret_cast<std::uintptr_t>(col) - col[5];
				return reinterpret_cast<const char*>(imageBase + col[3] + 16);  // ".?AVNiNode@@"
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return "";
			}
		}

		bool IsNode(const char* a_class)
		{
			return std::strstr(a_class, "Node@@") != nullptr;  // NiNode, BSFadeNode, BSLeafAnimNode, ...
		}

		bool IsGeometry(const char* a_class)
		{
			return std::strstr(a_class, "Geometry") != nullptr || std::strstr(a_class, "TriShape") != nullptr;
		}

		std::string NameOf(RE::NiAVObject* a_obj)
		{
			const char* name = a_obj->name.c_str();
			return name && *name ? std::string{ name } : std::string{ "(no name)" };
		}

		RE::NiAVObject* HeadNode(RE::NiAVObject* a_root)
		{
			for (const auto* name : kHeadNodes) {
				if (auto* node = a_root->GetObjectByName(RE::BSFixedString{ name })) {
					return node;
				}
			}
			return nullptr;
		}

		RE::NiAVObject* PlayerRoot()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) {
				return nullptr;
			}
			auto  lock = player->loadedData.LockRead();
			auto* data = *lock;
			return data ? data->data3D.get() : nullptr;
		}
	}

	void RevealPlayer()
	{
		std::scoped_lock lock{ g_mutex };
		auto* root = PlayerRoot();
		if (!root) {
			return;
		}
		Reveal(root, "body");
		for (const auto* name : kHeadNodes) {
			if (auto* node = root->GetObjectByName(RE::BSFixedString{ name })) {
				Reveal(node, name);
				break;
			}
		}
		if (!g_changed.empty()) {
			g_loggedOnce = true;
		}
	}

	std::string Describe()
	{
		std::scoped_lock lock{ g_mutex };
		auto* root = PlayerRoot();
		if (!root) {
			return "no 3D";
		}
		struct Visit
		{
			RE::NiAVObject* obj;
			bool            hiddenAbove;
			int             depth;
		};
		std::vector<Visit>       stack{ { root, false, 0 } };
		int                      geometry = 0, hiddenGeometry = 0, visited = 0;
		std::vector<std::string> hiddenNames, hiddenNodes;
		while (!stack.empty() && visited < 4000) {
			const auto v = stack.back();
			stack.pop_back();
			++visited;
			const bool  culled = IsCulled(v.obj);
			const bool  hidden = v.hiddenAbove || culled;
			const char* cls = ClassOf(v.obj);
			if (IsGeometry(cls)) {
				++geometry;
				if (hidden) {
					++hiddenGeometry;
					if (culled && hiddenNames.size() < 8) {
						hiddenNames.push_back(NameOf(v.obj));
					}
				}
				continue;
			}
			if (culled && v.obj != root && hiddenNodes.size() < 8) {
				hiddenNodes.push_back(NameOf(v.obj));
			}
			if (IsNode(cls) && v.depth < 64) {
				for (auto& child : static_cast<RE::NiNode*>(v.obj)->children) {
					if (auto* c = child.get()) {
						stack.push_back({ c, hidden, v.depth + 1 });
					}
				}
			}
		}
		auto* head = HeadNode(root);
		std::string out = std::format("root {}, head {}, {} pieces of geometry, {} of them hidden", IsCulled(root) ? "HIDDEN" : "shown",
			head ? (IsCulled(head) ? "HIDDEN" : "shown") : "missing", geometry, hiddenGeometry);
		const auto list = [](const std::vector<std::string>& a_names) {
			std::string text;
			for (const auto& name : a_names) {
				text += (text.empty() ? "" : ", ") + name;
			}
			return text;
		};
		if (!hiddenNames.empty()) {
			out += " (hidden themselves: " + list(hiddenNames) + ")";
		}
		if (!hiddenNodes.empty()) {
			out += "; hidden nodes: " + list(hiddenNodes);
		}
		return out;
	}

	bool ShowStuckParts()
	{
		std::scoped_lock lock{ g_mutex };
		auto* root = PlayerRoot();
		if (!root) {
			return false;
		}
		bool shown = false;
		if (IsCulled(root)) {
			SetCulled(root, false);
			shown = true;
		}
		if (auto* head = HeadNode(root); head && IsCulled(head)) {
			SetCulled(head, false);
			shown = true;
		}
		return shown;
	}

	void HidePlayer()
	{
		std::scoped_lock lock{ g_mutex };
		auto* root = PlayerRoot();
		if (!root || IsCulled(root)) {
			return;
		}
		const bool known = std::ranges::any_of(g_changed, [&](const Changed& c) { return c.object == root; });
		if (!known) {
			g_changed.push_back({ root, false });
			REX::INFO("Hiding the player (full body unavailable)");
		}
		SetCulled(root, true);
	}

	void Restore(bool a_visible)
	{
		std::scoped_lock lock{ g_mutex };
		auto* root = PlayerRoot();

		for (const auto& c : g_changed) {
			if (!root) {
				break;
			}
			// Only touch objects that still belong to the player's current 3D; if the game
			// rebuilt the player's model in the meantime, the old pointers are stale.
			bool stillOurs = c.object == root;
			if (!stillOurs) {
				for (const auto* name : kHeadNodes) {
					if (root->GetObjectByName(RE::BSFixedString{ name }) == c.object) {
						stillOurs = true;
						break;
					}
				}
			}
			if (!stillOurs) {
				continue;
			}
			// Decided by where the player is going back to, not by what the game is showing
			// right now: the game is still in its dialogue camera at this point, and hiding a
			// third-person player here left one frame without them after the conversation.
			if (IsCulled(c.object) == a_visible) {
				SetCulled(c.object, !a_visible);
			}
		}
		if (!g_changed.empty()) {
			REX::INFO("Player visibility restored ({} objects, {})", g_changed.size(), a_visible ? "shown" : "hidden");
		}
		g_changed.clear();
	}
}
