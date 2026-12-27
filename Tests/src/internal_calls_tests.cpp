#undef THN_ENGINE
#include <Thane.h>

using namespace Thane;

namespace {
    template<typename T> concept OpensActions      = requires { T::EndStep(); };
    template<typename T> concept OpensApplication  = requires(T& app) { app.CloseBeforeSystemDoes(); };
    template<typename T> concept OpensAppStates    = requires { T::ApplyChanges(); };
    template<typename T> concept OpensScene        = requires(T& scene) { scene.SetPaused(true); };
    template<typename T> concept OpensScenes       = requires { T::ApplySwitch(); };
    template<typename T> concept OpensSaves        = requires { T::ApplyRequests(); };
    template<typename T> concept OpensStorage      = requires { T::Shutdown(); };
    template<typename T> concept OpensRenderer     = requires { T::AddAppTime(0.0f); };
    template<typename T> concept OpensAssetManager = requires { T::ImportChangedSources(std::string()); } || requires { T::KeepShippedFiles(); } || requires { T::ReadChangedFiles(); };
    template<typename T> concept OpensAsset        = requires(T& asset) { asset.SetID(Thane::GUID()); };
    template<typename T> concept OpensFont         = requires { T::UseFallbacks(std::vector<Thane::GUID>()); } || requires { T::UseSettings(0, 0); };
    template<typename T> concept OpensScreen      = requires(T& screen) { screen.Update(0.0f); };
    template<typename T> concept OpensLanguages   = requires { T::Use(std::vector<Language>(), std::string()); };
    template<typename T> concept OpensPluralRules = requires { T::FindForm(std::string(), std::string()); };
    template<typename T> concept OpensDataTable  = requires(T& table) { table.GetRows(); } || requires(T& table) { table.GetRowType(); } || requires(T& table) { table.HasMistakes(); } || requires(T& table) { table.GetNewIDsByOldID(); };
    template<typename T> concept OpensDialogue    = requires(T& dialogue) { dialogue.GetParts(); } || requires(T& dialogue) { dialogue.GetNotes(); } || requires(T& dialogue) { dialogue.GetSpeakers(); } || requires(T& dialogue) { dialogue.RemembersLines(); };
    template<typename T> concept OpensSteps       = requires(T& steps) { steps.GetAll(); };
    template<typename T> concept OpensDialogues   = requires { T::Shutdown(); } || requires { T::Update(0.0f); } || requires { T::GetKnownNames(); } || requires { T::IsQuestion(std::string()); };
    template<typename T> concept OpensTables      = requires { T::Forget(); } || requires { T::HasRowsOf(std::string()); } || requires { T::HaveMistakes(); } || requires { T::ReadAgain(); } || requires { T::ForgetOldRows(); } || requires { T::template FindCurrentID<KnownVariable>(std::string()); };
    template<typename T> concept OpensEvents      = requires { T::template IsHeard<int>(); };
    template<typename T> concept OpensSent        = requires(T& sent) { sent.WasAskedFor(); };
    template<typename T> concept OpensTalk        = requires(T& talk) { talk.EndWaitOfMessage(1); } || requires(T& talk) { talk.StopWithNextUpdate(); };
    template<typename T> concept OpensPlace       = requires(T& place) { place.GetFields(); };
    template<typename T> concept OpensText        = requires(T& text) { text.WithValues(nullptr, {}); } || requires(T& text) { text.GetIDOrWords(); };
    template<typename T> concept OpensVariables   = requires { T::DescribeKind(1); } || requires { T::IsNumber(1); } || requires { T::GetNumber(1); } || requires { T::AddUp(1, 1); } || requires(T& values) { values.FindValue(std::string()); };
    template<typename T> concept OpensLayer       = requires(T& layer) { layer.RunUpdate(0.0f); };
    template<typename T> concept OpensUIStyle     = requires { T::GetEngineStyle(); };
    template<typename T> concept OpensScrollArea  = requires(T& area) { area.ScrollBy(Vec2f()); } || requires(T& area) { area.GetView(); };
    template<typename T> concept OpensStateMachine = requires(T& machine) { machine.SuggestState(std::string()); };

    static_assert(!OpensStateMachine<AnimStateMachine>);
    static_assert(!OpensUIStyle<UIStyle>);
    static_assert(!OpensActions<Actions>);
    static_assert(!OpensApplication<Application>);
    static_assert(!OpensAppStates<AppStates>);
    static_assert(!OpensScene<Scene>);
    static_assert(!OpensScenes<Scenes>);
    static_assert(!OpensSaves<Saves>);
    static_assert(!OpensStorage<Storage>);
    static_assert(!OpensRenderer<Renderer>);
    static_assert(!OpensAssetManager<AssetManager>);
    static_assert(!OpensAsset<Asset>);
    static_assert(!OpensFont<Font>);
    static_assert(!OpensScreen<Screen>);
    static_assert(!OpensLanguages<Languages>);
    static_assert(!OpensPluralRules<PluralRules>);
    static_assert(!OpensDataTable<DataTable>);
    static_assert(!OpensDialogue<Dialogue>);
    static_assert(!OpensSteps<DialogueSteps>);
    static_assert(!OpensDialogues<Dialogues>);
    static_assert(!OpensEvents<Events>);
    static_assert(!OpensSent<DialogueSent>);
    static_assert(!OpensTalk<Talk>);
    static_assert(!OpensPlace<TalkPlace>);
    static_assert(!OpensTables<Tables>);
    static_assert(!OpensText<Text>);
    static_assert(!OpensVariables<Variables>);
    static_assert(!OpensLayer<Layer>);
    static_assert(!OpensScrollArea<ScrollArea>);
    static_assert(!OpensScrollArea<Scroll>);
    static_assert(!OpensScrollArea<List>);
}

void MakeWhatScrollsAsAGameDoes(Screen& screen) {
    screen.Add<List>();
    screen.Add<Scroll>();
}

TimeHandle AnimateAWidgetAsAGameDoes(Scene& scene, Widget& widget) {
    return scene.AnimateValue(widget, &Widget::Opacity, 0.0f, { .Seconds = 1.0f });
}
