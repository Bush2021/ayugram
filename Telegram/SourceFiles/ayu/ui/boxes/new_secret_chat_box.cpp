// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Bush2021, 2027
#include "ayu/ui/boxes/new_secret_chat_box.h"

#include "boxes/peer_list_box.h"
#include "boxes/peer_list_controllers.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "window/window_peer_menu.h"
#include "window/window_session_controller.h"

namespace AyuUi {
namespace {

class Controller final : public ContactsBoxController {
public:
	explicit Controller(not_null<Window::SessionController*> window);

private:
	std::unique_ptr<PeerListRow> createRow(
		not_null<UserData*> user) override;
	void rowClicked(not_null<PeerListRow*> row) override;

	const not_null<Window::SessionController*> _window;

};

Controller::Controller(not_null<Window::SessionController*> window)
: ContactsBoxController(&window->session())
, _window(window) {
}

std::unique_ptr<PeerListRow> Controller::createRow(
		not_null<UserData*> user) {
	return Window::CanStartSecretChat(user)
		? ContactsBoxController::createRow(user)
		: nullptr;
}

void Controller::rowClicked(not_null<PeerListRow*> row) {
	Window::ShowStartSecretChatBox(_window, row->peer()->asUser());
}

} // namespace

void ShowNewSecretChatBox(not_null<Window::SessionController*> controller) {
	controller->show(Box<PeerListBox>(
		std::make_unique<Controller>(controller),
		[](not_null<PeerListBox*> box) {
			box->setTitle(tr::ayu_NewSecretChat());
			box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		}));
}

} // namespace AyuUi
