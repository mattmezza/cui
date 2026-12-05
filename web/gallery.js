/* SPDX-License-Identifier: MIT */
import {createSecureInputBridge} from "./secure_input.js";
import {createCuiShadowRenderer,cuiShadowWasmRasterizer} from "./modules/cui_shadow.js";
import {createCuiMeshRenderer} from "./modules/cui_mesh.js";
import {CUI_DRAW_V2,CUI_BACKGROUND_CENTER_RGBA8,CUI_BACKGROUND_COMMAND,prepareBackgrounds} from "./modules/cui_background.js";
import {canvasParagraphDirection,paintGradientText} from "./modules/cui_text_paint.js";
import {createShapedTextRenderer} from "./modules/cui_shaped_text.js";
import {buttonFocusModes,buttonGradientUsage,checkboxGradientUsage,switchGradientUsage,toggleGradientUsage,radioGradientUsage,progressGradientUsage,selectedUsage,paginationUsage,ratingUsage,timeFieldUsage,virtualInboxUsage,composedDataTableUsage,summaryDataTableUsage,liveDataTableUsage,pagedDataTableUsage,windowDataTableUsage,radioStyledUsage,radioControlledUsage,disclosureHeadingUsage,disclosureScopedUsage,carouselBasisUsage,iconTextDefaultsUsage,colorPickerPopupUsage,sheetUsage} from "./modules/cui_usage.js";
import {badgeLabelUsage} from "./modules/cui_usage.js";
import {resizableUsage} from "./modules/cui_resizable_usage.js";
import {stepperUsage} from "./modules/cui_stepper_usage.js";
import {spinnerUsage} from "./modules/cui_spinner_usage.js";
import {dropdownUsage} from "./modules/cui_dropdown_usage.js";
import {controlShadowUsage} from "./modules/cui_control_shadow_usage.js";
import {sliderUsage} from "./modules/slider_usage.js";
import {hoverCardAnchors,hoverCardUsage,tooltipUsage} from "./modules/cui_hover_card_usage.js";
import {dialogUsage} from "./modules/cui_dialog_usage.js";
import {themeTypographySnippet,notoSansFamily,notoSansCondensedFamily} from "./modules/cui_typography_usage.js";

const galleryAsset = name => new URL(name, import.meta.url);
const optionalShapedText='__CUI_GALLERY_OPTIONAL_SHAPED__';
const shapedTextRequested=optionalShapedText&&new URL(location.href).searchParams.get('text')==='shaped';
let shadowRenderer;
let shapedFonts=false;
let shapedTextFailed=false;
let shapedTextRenderer;
const meshRenderer=createCuiMeshRenderer();
let iconCatalog=null,apiIndex=null;
const $ = id => document.getElementById(id);
// Freeze the asset root before shareable paths change the current document URL.
const siteAssetRoot=new URL('.',document.baseURI);
const siteBaseElement=document.querySelector('base')||document.head.appendChild(document.createElement('base'));
const fragmentLinkBase=new URL(siteAssetRoot);
if(shapedTextRequested)fragmentLinkBase.searchParams.set('text','shaped');
siteBaseElement.href=fragmentLinkBase.href;
const controlShadowLabel=document.createElement('label');
controlShadowLabel.id='control-shadow-control';controlShadowLabel.hidden=true;
const controlShadowInput=document.createElement('input');
controlShadowInput.id='control-shadows';controlShadowInput.type='checkbox';
controlShadowInput.addEventListener('change',requestFrame);
controlShadowLabel.append(controlShadowInput,' Surface shadows');
$('control-size').after(controlShadowLabel);
const choiceCursorStories=new Set(['Select','Combobox','Menu','DropdownButton']);
const controlCursorStories=new Set(['Button','Checkbox','Switch','Toggle','Radio','NumberInput','DatePicker',...choiceCursorStories]);
const controlCursorChoices=[
 [-1,'Component cursor',''],[0,'Arrow cursor','DEFAULT'],[1,'Pointer cursor','POINTER'],
 [7,'Crosshair cursor','CROSSHAIR'],[8,'Grab cursor','GRAB'],[12,'Wait cursor','WAIT'],
 [13,'Help cursor','HELP']
];
const controlCursor=document.createElement('select');
controlCursor.id='control-cursor';
controlCursor.setAttribute('aria-label','Pointer cursor');
for(const [value,label] of controlCursorChoices)controlCursor.add(new Option(label,value));
controlCursor.hidden=true;
controlCursor.addEventListener('change',requestFrame);
$('control-size').after(controlCursor);
function controlShadowsEnabled(){return controlShadowInput.checked;}
const buttonFocusControl=document.createElement('select');
buttonFocusControl.id='button-focus';
buttonFocusControl.setAttribute('aria-label','Button focus treatment');
for(const [i,label] of ['Classic focus','Variant focus','Outer focus ring'].entries())
 buttonFocusControl.add(new Option(label,i));
buttonFocusControl.hidden=true;
buttonFocusControl.addEventListener('change',requestFrame);
$('button-collection').after(buttonFocusControl);
const buttonBackgroundLabel=document.createElement('label');
buttonBackgroundLabel.hidden=true;
const buttonBackgroundControl=document.createElement('input');
buttonBackgroundControl.id='button-gradient';buttonBackgroundControl.type='checkbox';
buttonBackgroundControl.addEventListener('change',requestFrame);
buttonBackgroundLabel.append(buttonBackgroundControl,' Gradient fills');
buttonFocusControl.after(buttonBackgroundLabel);
const checkboxBackgroundLabel=document.createElement('label');
checkboxBackgroundLabel.hidden=true;
const checkboxBackgroundControl=document.createElement('input');
checkboxBackgroundControl.id='checkbox-gradient';checkboxBackgroundControl.type='checkbox';
checkboxBackgroundControl.addEventListener('change',requestFrame);
checkboxBackgroundLabel.append(checkboxBackgroundControl,' Gradient fills');
$('checkbox-state').after(checkboxBackgroundLabel);
const switchBackgroundLabel=document.createElement('label');
switchBackgroundLabel.hidden=true;
const switchBackgroundControl=document.createElement('input');
switchBackgroundControl.id='switch-gradient';switchBackgroundControl.type='checkbox';
switchBackgroundControl.addEventListener('change',requestFrame);
switchBackgroundLabel.append(switchBackgroundControl,' Gradient fills');
$('switch-color-control').after(switchBackgroundLabel);
const toggleBackgroundLabel=document.createElement('label');
toggleBackgroundLabel.hidden=true;
const toggleBackgroundControl=document.createElement('input');
toggleBackgroundControl.id='toggle-gradient';toggleBackgroundControl.type='checkbox';
toggleBackgroundControl.addEventListener('change',requestFrame);
toggleBackgroundLabel.append(toggleBackgroundControl,' Gradient fills');
$('toggle-selection').after(toggleBackgroundLabel);
const radioBackgroundLabel=document.createElement('label');
radioBackgroundLabel.hidden=true;
const radioBackgroundControl=document.createElement('input');
radioBackgroundControl.id='radio-gradient';radioBackgroundControl.type='checkbox';
radioBackgroundControl.addEventListener('change',requestFrame);
radioBackgroundLabel.append(radioBackgroundControl,' Gradient fills');
$('radio-styled-cards-control').after(radioBackgroundLabel);
const progressBackgroundLabel=document.createElement('label');
progressBackgroundLabel.hidden=true;
const progressBackgroundControl=document.createElement('input');
progressBackgroundControl.id='progress-gradient';progressBackgroundControl.type='checkbox';
progressBackgroundControl.addEventListener('change',requestFrame);
progressBackgroundLabel.append(progressBackgroundControl,' Gradient fills');
$('progress-mode').after(progressBackgroundLabel);
let backgroundCanvas=null;
const textareaLayout=document.createElement('select');
textareaLayout.id='textarea-layout';
textareaLayout.setAttribute('aria-label','Textarea layout');
textareaLayout.add(new Option('Standalone','0'));
textareaLayout.add(new Option('With details panel','1'));
textareaLayout.hidden=true;
$('textarea-rows').before(textareaLayout);
const textareaColumnsExample=`#include "cui/cui_components.h"
#include "cui/cui_multiline_events.h"
#include "cui/cui_responsive.h"

/* Use the available inner width after your outer padding.
   Retain edit and state between frames. */
void render_notes(cui_context *ui, const cui_theme *theme, float width,
                  cui_id row_id, cui_id notes_id, cui_id details_id,
                  cui_edit *edit, cui_textarea_state *state) {
    const float gap = 12;
    const cui_responsive_column columns[] = {{144, 1}, {144, 0}};
    float panes[2];
    bool side_by_side = cui_responsive_columns(cui_responsive_query(width, NULL),
                                                columns, 2, gap, panes);
    cui_begin_box(ui, row_id, (cui_box){.width = width, .fixed_width = true,
                                         .row = side_by_side, .gap = gap});
    const cui_scrollbar_style overlay = {.visibility = CUI_SCROLLBAR_AUTO_HIDE};
    /* Wrap at the side-by-side allocation. Keep state and rows until cui_end_frame. */
    cui_textarea_reflow_v1(ui, notes_id, theme, cui_string("Project notes"), edit, state,
        (cui_textarea_options){.width = -1, .auto_grow = true, .max_rows = 8,
                               .scrollbar_style = &overlay},
        (cui_component_text_handler){0});
    cui_begin_box(ui, details_id,
        (cui_box){.width = side_by_side ? panes[1] : width, .fixed_width = true,
                   .padding = 12, .background = theme->muted_background});
    cui_label(ui, theme, cui_string("Details"));
    cui_label(ui, theme, cui_string("Team draft"));
    cui_end_box(ui);
    cui_end_box(ui);
}`;
textareaLayout.addEventListener('change',()=>{
 $('snippet').textContent=textareaLayout.value==='1'?textareaColumnsExample:snippets.Textarea;
 requestFrame();
});
const sliderControls=document.createElement('span');
sliderControls.id='slider-controls';sliderControls.hidden=true;
for(const [key,label,choices,initial] of [
 ['kind','Values',[[0,'Single'],[1,'Range']],0],
 ['axis','Orientation',[[0,'Horizontal'],[1,'Vertical']],0],
 ['reverse','Direction',[[0,'Forward'],[1,'Reverse']],0],
 ['scale','Scale',[[0,'Linear'],[1,'Logarithmic']],0],
 ['accept','Owner policy',[[1,'Accept proposals'],[0,'Reject proposals']],1]]) {
 const wrapper=document.createElement('label');wrapper.textContent=label+' ';
 const input=document.createElement('select');input.id='slider-'+key;input.setAttribute('aria-label','Slider '+label);
 for(const [value,text] of choices){const option=document.createElement('option');option.value=value;option.textContent=text;input.append(option);}
 input.value=initial;input.addEventListener('change',requestFrame);wrapper.append(input);sliderControls.append(wrapper,' ');
}
const sliderBackgroundLabel=document.createElement('label');
const sliderBackgroundControl=document.createElement('input');
sliderBackgroundControl.id='slider-gradient';sliderBackgroundControl.type='checkbox';
sliderBackgroundControl.addEventListener('change',requestFrame);
sliderBackgroundLabel.append(sliderBackgroundControl,' Gradient fills');
sliderBackgroundLabel.hidden=typeof OffscreenCanvas!=='function';
sliderControls.append(sliderBackgroundLabel);
$('control-size').after(sliderControls);
function sliderValues(){return ['kind','axis','reverse','scale','accept'].map(k=>Number($('slider-'+k).value));}
function resetSliderControls(){
 for(const [k,v] of Object.entries({kind:0,axis:0,reverse:0,scale:0,accept:1}))$('slider-'+k).value=String(v);
 sliderBackgroundControl.checked=false;
}
const badgeInboxExample='__CUI_BADGE_INBOX__';
const plotWeeklyExample='__CUI_PLOT_WEEKLY_DEPLOYMENTS__';
const chartLegendExample='__CUI_CHART_SERIES_LEGEND__';
const settingsAlertDescriptionExample='__CUI_SETTINGS_ALERT_DESCRIPTION__';
const settingsWorkspaceExample='__CUI_SETTINGS_WORKSPACE_EXAMPLE__';
let settingsRevealWorkspace=false;
const badgeLayout=document.createElement('select');
badgeLayout.id='badge-layout';
badgeLayout.setAttribute('aria-label','Badge example');
badgeLayout.add(new Option('Support inbox','0'));
badgeLayout.add(new Option('Compare variants','1'));
badgeLayout.add(new Option('Text labels','2'));
badgeLayout.hidden=true;
$('control-size').after(badgeLayout);
badgeLayout.addEventListener('change',()=>{syncBadgeControls();requestFrame();});
function syncBadgeControls(){
 const inbox=badgeLayout.value==='0';
 const textLabels=badgeLayout.value==='2';
 $('design-size').hidden=inbox;
 $('disabled').parentElement.hidden=textLabels;
 $('snippet').textContent=inbox?badgeInboxExample:textLabels?badgeLabelUsage(Number($('design-size').value)):snippets.Badge;
}
const skeletonControls=document.createElement('span');
skeletonControls.hidden=true;
function skeletonControl(id,label,choices){
 const input=document.createElement('select');
 input.id='skeleton-'+id;
 input.setAttribute('aria-label','Skeleton '+label);
 for(const [value,text] of choices)input.add(new Option(text,value));
 input.addEventListener('change',()=>{syncSkeletonControls();requestFrame();});
 skeletonControls.append(input,' ');
 return input;
}
const skeletonLayout=skeletonControl('layout','layout',[[0,'Profile card'],[1,'Article list'],[2,'Table rows']]);
const skeletonState=skeletonControl('state','state',[[1,'Loading'],[0,'Loaded']]);
const skeletonRem=skeletonControl('rem','base size',[[12,'12px base'],[16,'16px base'],[20,'20px base']]);
const skeletonAppearance=skeletonControl('appearance','appearance',[[0,'Theme'],[1,'Secondary'],[2,'Accent']]);
$('control-size').after(skeletonControls);
function syncSkeletonControls(){
 skeletonAppearance.hidden=skeletonState.value==='0';
 const color=skeletonAppearance.value==='1'?'style.secondary = true;\n':
  skeletonAppearance.value==='2'?'style.custom_background = true;\nstyle.root.background = theme.primary;\n':'';
 $('snippet').textContent=snippets.Skeleton.replace('double next_wake',color+'double next_wake')
  .replace('SKELETON_EXAMPLE_PROFILE',['SKELETON_EXAMPLE_PROFILE','SKELETON_EXAMPLE_ARTICLES','SKELETON_EXAMPLE_TABLE'][Number(skeletonLayout.value)])
  .replace('16.0f',skeletonRem.value+'.0f');
}
const stepperControls=document.createElement('span');
stepperControls.id='stepper-controls';stepperControls.hidden=true;
function stepperControl(id,label,options,value){
 const wrapper=document.createElement('label');wrapper.textContent=label+' ';
 const input=document.createElement('select');input.id='stepper-'+id;input.setAttribute('aria-label','Stepper '+label);
 for(const [v,text] of options){const option=document.createElement('option');option.value=v;option.textContent=text;input.append(option);}
 input.value=value;input.addEventListener('change',requestFrame);wrapper.append(input);stepperControls.append(wrapper,' ');return input;
}
stepperControl('mode','Layout',[[2,'Fill available space'],[3,'Wrap labels'],[4,'Centered labels'],[1,'Fixed connectors'],[0,'Buttons']],2);
stepperControl('axis','Orientation',[[2,'Auto'],[1,'Vertical'],[0,'Horizontal']],2);
stepperControl('density','Source density',[[0,'MD (24px)'],[1,'XS (8px, no glyph)'],[2,'SM (18px)'],[3,'LG (32px)']],0);
stepperControl('icons','Custom icons',[[0,'Ordinals'],[1,'RGBA bitmap masks']],0);
stepperControl('design','Design scale',[[0,'Source density'],...['xs','sm','base','md','lg','xl','2xl','3xl','4xl','5xl','6xl','7xl','8xl','9xl'].map((s,i)=>[i+1,s])],0);
const stepperType=stepperControl('type','Typography',[[0,'Default'],[1,'Scoped serif']],0);
$('control-size').after(stepperControls);
function stepperValues(){return ['mode','axis','density','icons','design'].map(k=>Number($('stepper-'+k).value));}
function resetStepperControls(){for(const [k,v] of Object.entries({mode:2,axis:2,density:0,icons:0,design:0,type:0}))$('stepper-'+k).value=String(v);}
const popoverControls=document.createElement('span');
popoverControls.id='popover-controls';popoverControls.hidden=true;
const popoverAnchors=['TOP_LEFT','TOP_CENTER','TOP_RIGHT','BOTTOM_LEFT','BOTTOM_CENTER','BOTTOM_RIGHT','LEFT_CENTER','RIGHT_CENTER'];
function popoverControl(id,label,options,value){
 const wrapper=document.createElement('label');wrapper.textContent=label+' ';
 const input=document.createElement(options?'select':'input');input.id='popover-'+id;
 input.setAttribute('aria-label','Popover '+label);
 if(options)for(const [v,text] of options){const option=document.createElement('option');option.value=v;option.textContent=text;input.append(option);}
 else input.type='checkbox';
 if(options)input.value=value;else input.checked=!!value;
 input.addEventListener('change',requestFrame);wrapper.append(input);popoverControls.append(wrapper,' ');return input;
}
popoverControl('mode','Example',[[0,'Legacy placement'],[1,'Source anchors (opt in)'],[2,'Inside a dialog']],0);
popoverControl('trigger','Trigger',[[0,'Click, tap, or keyboard'],[1,'Right-click, tap, or keyboard']],0);
popoverControl('appearance','Panel style',[[0,'Themed panel'],[1,'Bare panel'],[2,'Custom panel']],0);
popoverControl('dismissal','Dismissal',[[0,'Automatic'],[1,'Owner allows'],[2,'Owner keeps open']],0);
popoverControl('anchor','Popup anchor',popoverAnchors.map((name,i)=>[i,name.toLowerCase().replaceAll('_',' ')]),0);
popoverControl('custom-offset','Custom signed gap',null,false);
popoverControl('offset','Gap',[-24,-8,0,8,24].map(n=>[n,String(n)]),8);
popoverControl('arrow','Arrow',null,true);
popoverControl('rem','Reference rem',[[0,'Default (16px)'],[16,'16px'],[24,'24px'],[32,'32px']],16);
popoverControl('edge','Edge clamp',null,false);
popoverControl('opacity','Opacity',[[1,'100%'],[.5,'50%']],1);
popoverControl('inert','Inert ancestor',null,false);
popoverControl('modal','Modal above card',null,false);
$('surface-variant').after(popoverControls);
const dialogBodyControl=document.createElement('label');
dialogBodyControl.id='dialog-long-body-control';dialogBodyControl.hidden=true;
const dialogLongBody=document.createElement('input');
dialogLongBody.id='dialog-long-body';dialogLongBody.type='checkbox';
dialogLongBody.addEventListener('change',requestFrame);
dialogBodyControl.append(dialogLongBody,' Long body');
$('surface-variant').after(dialogBodyControl);
const dialogBackdrop=document.createElement('select');
dialogBackdrop.id='dialog-backdrop';dialogBackdrop.hidden=true;
dialogBackdrop.setAttribute('aria-label','Dialog backdrop');
dialogBackdrop.append(new Option('Default backdrop','0'),new Option('Tinted backdrop','1'),
 new Option('Clear backdrop','2'));
dialogBackdrop.addEventListener('change',requestFrame);
dialogBodyControl.after(dialogBackdrop);
const dialogTypeControl=document.createElement('label');
dialogTypeControl.hidden=true;
const dialogLargeType=document.createElement('input');
dialogLargeType.id='dialog-large-type';dialogLargeType.type='checkbox';
dialogLargeType.addEventListener('change',requestFrame);
dialogTypeControl.append(dialogLargeType,' Larger type');
dialogBackdrop.after(dialogTypeControl);
const formTypeControl=document.createElement('label');
formTypeControl.hidden=true;
const formLargeType=document.createElement('input');
formLargeType.id='form-large-type';formLargeType.type='checkbox';
formLargeType.addEventListener('change',requestFrame);
formTypeControl.append(formLargeType,' Larger type');
$('form-mode').after(formTypeControl);
const noticeTypeControl=document.createElement('label');
noticeTypeControl.hidden=true;
const noticeLargeType=document.createElement('input');
noticeLargeType.id='status-large-type';noticeLargeType.type='checkbox';
noticeLargeType.addEventListener('change',requestFrame);
noticeTypeControl.append(noticeLargeType,' Larger type');
formTypeControl.after(noticeTypeControl);
const sheetAppearance=document.createElement('select');
sheetAppearance.id='sheet-appearance';sheetAppearance.hidden=true;
sheetAppearance.setAttribute('aria-label','Sheet appearance');
sheetAppearance.append(new Option('Theme surface','0'),new Option('Accent panel','1'),
 new Option('Clear backdrop','2'));
sheetAppearance.addEventListener('change',requestFrame);
$('surface-variant').after(sheetAppearance);
const sheetPlacement=document.createElement('select');
sheetPlacement.id='sheet-placement';sheetPlacement.hidden=true;
sheetPlacement.setAttribute('aria-label','Sheet panel insets');
sheetPlacement.append(new Option('Flush to edge','0'),new Option('Inset for window chrome','1'));
sheetPlacement.addEventListener('change',requestFrame);
sheetAppearance.after(sheetPlacement);
const sheetInput=document.createElement('select');
sheetInput.id='sheet-input';sheetInput.hidden=true;
sheetInput.setAttribute('aria-label','Sheet input mode');
sheetInput.append(new Option('Modal drawer','0'),new Option('Nonmodal inspector','1'),new Option('Inspector with trapped focus','2'));
sheetInput.addEventListener('change',requestFrame);
sheetPlacement.after(sheetInput);
const sheetHeader=document.createElement('select');
sheetHeader.id='sheet-header';sheetHeader.hidden=true;
sheetHeader.setAttribute('aria-label','Sheet header');
sheetHeader.append(new Option('Text title','0'),new Option('Title and Reset','1'));
sheetHeader.addEventListener('change',requestFrame);
sheetInput.after(sheetHeader);
const sheetTypeControl=document.createElement('label');
sheetTypeControl.hidden=true;
const sheetLargeType=document.createElement('input');
sheetLargeType.id='sheet-large-type';sheetLargeType.type='checkbox';
sheetLargeType.addEventListener('change',requestFrame);
sheetTypeControl.append(sheetLargeType,' Larger type');
sheetHeader.after(sheetTypeControl);
function popoverValues(){return [Number($('popover-mode').value),Number($('popover-anchor').value),
 Number($('popover-custom-offset').checked),Number($('popover-offset').value),Number($('popover-arrow').checked),
 Number($('popover-rem').value),Number($('popover-edge').checked),Number($('popover-opacity').value),
 Number($('popover-inert').checked),Number($('popover-modal').checked),Number($('popover-trigger').value),
 Number($('popover-appearance').value),Number($('popover-dismissal').value)];}
const tabsReorderUsage = `#include <cui/cui_tabs_events.h>
#include <string.h>

/* Keep this state across frames. Give each item a unique, stable ID. */
typedef struct {
    cui_id selected;
    cui_tab_drag_state drag;
} workspace_tabs;

cui_tabs_reorder_request_v1 draw_workspace_tabs(
    cui_context *ui, cui_id id, const cui_theme *theme, workspace_tabs *tabs,
    const cui_choice_item *items, size_t count, cui_tabs_options options,
    cui_tab_panel_fn draw_panel, void *user) {
    /* Set options.scroll and a positive bar_extent for a bounded strip.
       Dragging to its edge then continues scrolling while held. */
    options.drag = &tabs->drag;
    return cui_tabs_reorder_events_v1(ui, id, theme, items, count, &tabs->selected,
                                      options, draw_panel, user,
                                      (cui_tabs_handler){0}).reorder;
}

/* After the frame, apply the request to the application's item array.
   The panel callback uses the current array to map its index to a tab ID. */
void apply_workspace_tab_move(cui_tabs_reorder_request_v1 move,
                              cui_choice_item *items, size_t count) {
    if (!move.moved)
        return;
    size_t from = count, to = count;
    for (size_t i = 0; i < count; ++i) {
        if (items[i].id == move.moved)
            from = i;
        if (items[i].id == move.before)
            to = i;
    }
    if (from == count || (move.before && to == count))
        return;

    cui_choice_item moved = items[from];
    if (from < to) {
        --to;
        memmove(&items[from], &items[from + 1], (to - from) * sizeof *items);
    } else {
        memmove(&items[to + 1], &items[to], (from - to) * sizeof *items);
    }
    items[to] = moved;
}`;

function choiceCursorUsage(cursor,id,items,count,indent=''){
 return cursor?`
${indent}(void)cui_set_cursor(ui, ${id}, CUI_CURSOR_${cursor});
${indent}for (size_t row = 0; row < ${count}; ++row)
${indent}    (void)cui_set_cursor(ui, ${items}[row].id, CUI_CURSOR_${cursor});`:'';
}

function scopedTypographyUsage(submit,size=24,lineHeight=40){
 return `cui_begin_box(ui, 0, (cui_box){.width = -1});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
              CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
    .font_size = ${size}, .line_height = ${lineHeight},
});
${submit}
cui_end_box(ui);`;
}

function choiceDialogUsage(select,multiple,cursor='',typography=false){
 const selection=multiple?'bool *selected':'cui_id *selected';
 const present=select?`popup->overlay.modal = false;
    ${multiple?'cui_select_multi':'cui_select'}(ui, field, theme, cui_string("Delivery"),
        cui_string("${multiple?'Select services':'Select a service'}"), items, 3, selected, popup, options);`:
  multiple?`bool filtered_selected[3];
    cui_combobox_multi(ui, field, theme, cui_string("Find fruit"), query,
                       items, 3, filtered, filtered_selected, 3, selected, popup, options);`:
  `cui_combobox(ui, field, theme, cui_string("Find a fruit"), query,
                 items, 3, filtered, 3, selected, popup, options);`;
 return `#include <cui/cui_components.h>
#include <cui/cui_choice.h>
#include <cui/cui_surface.h>

/* Initialize dialog and popup once with distinct IDs. Retain ${select?'the selection':'query and selection'}. */
void ${select?'service_chooser':'fruit_chooser'}(cui_context *ui, const cui_theme *theme, cui_id trigger, cui_id field,
                   cui_surface_state *dialog, cui_choice_popup *popup,${select?'':' cui_edit *query,'}
                   ${selection}, cui_rect viewport) {
    if (cui_button(ui, trigger, theme, cui_string("Choose ${select?'a service':'fruit'} in a dialog"), false))
        cui_surface_open(ui, dialog, trigger);
    const float dialog_width = viewport.w > 394 ? 370 : viewport.w - 24;
    if (!cui_surface_begin(ui, theme, dialog, cui_string("${select?'Service':'Fruit'} selection"),
                           (cui_str){0}, (cui_surface_options){
                               .viewport = viewport, .width = dialog_width, .height = 250})) {
        if (popup->overlay.open) {
            cui_id focus = cui_focused(ui);
            cui_overlay_close(ui, &popup->overlay);
            cui_focus(ui, focus);
        }
        return;
    }
    const cui_choice_item items[] = {${select?`
        {cui_id_from(ui, "standard"), cui_string("Standard"), false},
        {cui_id_from(ui, "priority"), cui_string("Priority"), false},
        {cui_id_from(ui, "unavailable"), cui_string("Unavailable"), true},`:`
        {cui_id_from(ui, "apple"), cui_string("Apple"), false},
        {cui_id_from(ui, "apricot"), cui_string("Apricot"), false},
        {cui_id_from(ui, "banana"), cui_string("Banana"), false},`}
    };
${select?'':'    cui_choice_item filtered[3];\n'}    cui_choice_popup_options options = {.viewport = viewport, .width = 260};
    if (options.width > dialog_width - 2 * theme->padding)
        options.width = dialog_width - 2 * theme->padding;
    ${typography?scopedTypographyUsage(present.replaceAll('\n    ','\n')).replaceAll('\n','\n    '):present}${choiceCursorUsage(cursor,'field','items','3','    ')}
    cui_surface_end(ui);
}`;
}

function popoverUsage(){
 const [mode,anchor,custom,offset,arrow,rem,edge,opacity,inert,modal,secondary,appearance,dismissal]=popoverValues();
 if(mode===2)return `#include <cui/cui_components.h>

/* Initialize dialog and popup with distinct IDs before the first frame. */
void draw_account_settings(cui_context *ui, const cui_theme *theme,
    cui_surface_state *dialog, cui_surface_state *popup, cui_rect viewport) {
    cui_id open = cui_id_from(ui, "open-workspace");
    if (cui_button(ui, open, theme, cui_string("Open workspace"), false))
        cui_surface_open(ui, dialog, open);
    if (!cui_surface_begin(ui, theme, dialog, cui_string("Workspace"), (cui_str){0},
        (cui_surface_options){.viewport = viewport, .width = 360, .height = 260})) {
        if (popup->overlay.open) {
            cui_id focus = cui_focused(ui);
            cui_surface_close(ui, popup, CUI_SURFACE_CANCELLED);
            cui_focus(ui, focus);
        }
        return;
    }
    cui_id trigger = cui_id_from(ui, "open-account");
    if (cui_button(ui, trigger, theme, cui_string("Account settings"), false))
        cui_surface_open(ui, popup, trigger);
    bool shown = cui_popover_begin(ui, theme, popup, cui_string("Account settings"),
        (cui_str){0}, (cui_surface_options){.viewport = viewport,
          .anchor = cui_bounds(ui, trigger), .width = 240, .height = 120, .layer = 120},
        (cui_popover_position){.mode = CUI_POPOVER_POSITION_ANCHOR});
    if (shown) {
        cui_label(ui, theme, cui_string("Signed in as Alex Morgan"));
        cui_surface_end(ui);
    }
    (void)cui_popover_link_trigger(ui, popup, trigger, shown);
    cui_surface_end(ui);
}`;
 const trigger=secondary?`    bool activated = false;
    cui_button_ex(ui, trigger, theme, cui_string("Open account card"),
        (cui_button_options){.open = card->overlay.open,
            .on_click_event = account_keyboard_or_touch, .action_user = &activated});
    if (card->overlay.open)
        account_keep_trigger_touch(ui, trigger);
    bool secondary_pressed = cui_popover_take_secondary_press(ui, trigger);
    bool toggle = activated || secondary_pressed;
    bool opening = toggle && !card->overlay.open;
    if (toggle && !opening)
        cui_surface_request_close(ui, card, CUI_SURFACE_CLOSED);`:
    `    bool opening = cui_button(ui, trigger, theme, cui_string("Open account card"), false);`;
 const placement=mode?'position':'(cui_popover_position){0}';
 const position=mode?`    cui_popover_position position = {
        .mode = CUI_POPOVER_POSITION_ANCHOR, .anchor = CUI_POPOVER_${popoverAnchors[anchor]},
        .reference_rem = ${rem}, .custom_offset = ${!!custom}, .offset = ${offset}, .arrow = ${!!arrow}};
    /* Reference rem comes from app/host root sizing, never the theme font. */
    cui_begin_box(ui, cui_id_from(ui, "account-stage"),
        (cui_box){.width = width - 48, .height = height - 48,
          .align_x = CUI_ALIGN_${edge?'END':'CENTER'}, .align_y = CUI_ALIGN_${edge?'END':'CENTER'},
          .custom_opacity = true, .opacity = ${Number(opacity).toFixed(1)}f, .inert = ${!!inert}});`:'';
 return `#include <cui/cui_surface.h>
#include <cui/cui_components.h>
${secondary?`static void account_keyboard_or_touch(void *user, const cui_button_click_event *event) {
    if (event->origin != CUI_BUTTON_CLICK_POINTER || event->pointer_type == CUI_POINTER_TOUCH)
        *(bool *)user = true;
}
static void account_keep_trigger_touch(cui_context *ui, cui_id trigger) {
    /* A tap toggles on release. Its down belongs to the trigger. */
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (events[i].type == CUI_EVENT_POINTER_DOWN && events[i].pointer_type == CUI_POINTER_TOUCH &&
            events[i].pointer_button == CUI_POINTER_PRIMARY && !cui_event_consumed(ui, i) &&
            cui_event_target(ui, i) == trigger)
            cui_consume_event(ui, i);
}
`:''}${dismissal?`static bool account_dismiss(void *user, const cui_popover_dismiss_request_v1 *request) {
${dismissal===2?`    (void)user;
    (void)request;
    return false;`:`    *(bool *)user = request->requested_open;
    return true;`}
}
`:''}/* Retain card and layer across frames. Call init once before drawing. */
void account_init(cui_context *ui, cui_surface_state *card, cui_surface_state *layer) {
    cui_surface_init(card, cui_id_from(ui, "account"), CUI_SURFACE_POPOVER);
    cui_surface_init(layer, cui_id_from(ui, "account-modal"), CUI_SURFACE_DIALOG);
}
${modal&&mode?`/* Call from an application action after opening the card. */
void account_modal_open(cui_context *ui, cui_surface_state *layer) {
    cui_surface_open(ui, layer, 0);
}
`:''}void account_draw(cui_context *ui, const cui_theme *theme,
        cui_surface_state *card, cui_surface_state *layer, bool *previews,${dismissal?' bool *account_open,':''}
        float width, float height) {
    (void)layer;
${position}
    cui_id trigger = cui_id_from(ui, "account-trigger");
${trigger}
    if (opening)
        ${dismissal?'*account_open = true;':'cui_surface_open(ui, card, trigger);'}
    cui_surface_options options = {.viewport = {0, 0, width, height},
        .anchor = cui_bounds(ui, trigger), .width = width > 500 ? 340 : width - 48,
        .height = 190, .margin = 12, .side = CUI_POPUP_BELOW,
        .popover_appearance = CUI_POPOVER_APPEARANCE_${appearance===1?'NONE':'SOURCE'}};
${appearance===2?`    options.popover_refinement = (cui_popover_refinement){
        .flags = CUI_POPOVER_REFINE_BACKGROUND | CUI_POPOVER_REFINE_FOREGROUND |
                 CUI_POPOVER_REFINE_RADIUS | CUI_POPOVER_REFINE_PADDING | CUI_POPOVER_REFINE_BORDER,
        .background = theme->secondary, .foreground = theme->secondary_foreground,
        .border = theme->focus, .radius = 14, .padding = 16, .border_width = 2};
`:''}${dismissal?`    /* Initialize *account_open to false. Keep it across frames. */
    bool admitted = cui_popover_begin_controlled_v1(ui, theme, card,
        cui_string("Alex Morgan"), cui_string("Project maintainer"), options, ${placement},
        CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER,
        (cui_popover_control_v1){.trigger = trigger, .open = *account_open,
            .on_dismiss = account_dismiss, .user = account_open}).submitted;`:`    bool admitted = cui_popover_begin_with_outside_focus(ui, theme, card,
        cui_string("Alex Morgan"), cui_string("Project maintainer"), options, ${placement},
        CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER);`}
    if (admitted) {
        cui_id profile = cui_id_from(ui, "view-profile");
        if (opening)
            cui_focus(ui, profile);
        if (cui_button(ui, profile, theme, cui_string("View profile"), false)){${dismissal?`
            *account_open = false;
            cui_invalidate(ui);`:`
            cui_surface_close(ui, card, CUI_SURFACE_ACCEPTED);`}
        }
        cui_surface_end(ui);
    }
    (void)cui_popover_link_trigger(ui, card, trigger, admitted);
${mode?'    cui_end_box(ui);\n':''}    /* An outside control keeps its click and focus when the Popover closes. */
    float previews_y = ${mode?'24':'height - theme->control_height - 24'};
    cui_begin_absolute_box(ui, 0, (cui_box){0},
        (cui_rect){24, previews_y, width - 48, theme->control_height});
    cui_checkbox(ui, cui_id_from(ui, "show-previews"), theme, cui_string("Show previews"),
                 previews, false);
    cui_end_box(ui);
${modal&&mode?`    cui_surface_options modal = {.viewport = {0, 0, width, height},
        .width = width > 500 ? 260 : width - 72, .height = 120, .layer = 200};
    if (cui_surface_begin(ui, theme, layer, cui_string("Layering modal"),
            cui_string("The account card remains below"), modal))
        cui_surface_end(ui);
`:''}}
/* Source anchors clamp without flipping or shrinking. Arrows are decoration;
 * keep the mesh-capable host and state alive through draw-list consumption.
 * Open the card before selecting inert/modal demonstration controls. */`;
}
function componentSlug(name){return name.toLowerCase().replace(/[^a-z0-9]+/g,'-').replace(/^-|-$/g,'');}
function shareRoute(path,raw,title,description){
 document.body.dataset.route=raw;
 if(!raw.startsWith('docs/'))document.querySelector('link[rel=alternate][type="text/markdown"]')?.remove();
 const address=new URL(path,siteAssetRoot);address.hash=raw;
 if(shapedTextRequested)address.searchParams.set('text','shaped');
 if(location.href!==address.href)history.replaceState(null,'',address.href);
 const canonical=new URL(path,document.body.dataset.siteUrl||'https://matteo.merola.co/cui/').href;
 document.querySelector('link[rel=canonical]')?.setAttribute('href',canonical);
 for(const [selector,value] of [['meta[name=description]',description],['meta[property="og:title"]',title],['meta[property="og:description"]',description],['meta[property="og:url"]',canonical],['meta[name="twitter:title"]',title],['meta[name="twitter:description"]',description]])document.querySelector(selector)?.setAttribute('content',value);
}
const questionnaireProgressControl=document.createElement('select');
questionnaireProgressControl.id='questionnaire-progress';questionnaireProgressControl.hidden=true;
questionnaireProgressControl.setAttribute('aria-label','Questionnaire progress presentation');
for(const [value,label] of [['0','Default progress'],['1','Localized progress'],['2','Short visible count'],['3','Decorative progress'],['4','Text metrics']]){
 const option=document.createElement('option');option.value=value;option.textContent=label;questionnaireProgressControl.append(option);
}
$('questionnaire-size').after(questionnaireProgressControl);
questionnaireProgressControl.addEventListener('change',requestFrame);
const questionnairePresentationControl=document.createElement('select');
questionnairePresentationControl.id='questionnaire-presentation';questionnairePresentationControl.hidden=true;
questionnairePresentationControl.setAttribute('aria-label','Questionnaire named text presentation');
for(const [value,label] of [['0','Default text'],['1','Named text parts'],['2','Localized token text'],['3','Refined text metrics'],['4','Decorative error content']]){
 const option=document.createElement('option');option.value=value;option.textContent=label;questionnairePresentationControl.append(option);
}
questionnaireProgressControl.after(questionnairePresentationControl);
questionnairePresentationControl.addEventListener('change',requestFrame);
function questionnairePresentationUsage(mode){
 if(!mode)return null;
 const custom=mode===4?`static void error_child(cui_context *ui, cui_id id,
        const cui_questionnaire_text_view *view, void *user) {
    (void)user;
    cui_begin_box(ui, id, (cui_box){.width = -1, .gap = 4});
    cui_begin_box(ui, 0, (cui_box){.width = 88, .height = 3, .background = view->color});
    cui_end_box(ui);
    cui_text_ex(ui, view->text, view->font_size, view->color, view->line_height, view->style);
    cui_end_box(ui);
}
`:'';
 const policy=mode>=2?'CUI_QUESTIONNAIRE_TEXT_TOKENS':'CUI_QUESTIONNAIRE_TEXT_LEGACY';
 const choiceRefine=mode===3?', .text = {.fields = CUI_QUESTIONNAIRE_TEXT_SIZE | CUI_QUESTIONNAIRE_TEXT_LINE_HEIGHT | CUI_QUESTIONNAIRE_TEXT_STYLE, .font_size = 17, .line_height = 26, .style = {.weight = CUI_TEXT_WEIGHT_NORMAL}}':'';
 const refine=mode===3?`    text.text = (cui_questionnaire_text_refinement){
        .fields = CUI_QUESTIONNAIRE_TEXT_SIZE | CUI_QUESTIONNAIRE_TEXT_LINE_HEIGHT |
                  CUI_QUESTIONNAIRE_TEXT_STYLE,
        .font_size = 17, .line_height = 26, .style = {.weight = CUI_TEXT_WEIGHT_NORMAL}};`:'';
 const localized=mode>=2?`        text.fields = CUI_QUESTIONNAIRE_TEXT_VISIBLE;
        text.visible = cui_string("Wählen Sie eine Richtung für Ihr nächstes Projekt. Die Beschreibung bleibt auch auf einem schmalen Bildschirm vollständig lesbar.");`:'';
 const error=mode===4?`        text.fields = CUI_QUESTIONNAIRE_TEXT_VISIBLE;
        text.visible = cui_string("Bitte prüfen Sie Ihre Auswahl.");
        text.render_child = error_child;`:'';
 return `#include <cui/cui_questionnaire_presentation.h>
/* Model/editor bytes survive frames; callbacks and stack descriptors are borrowed
 * only during submission. Reserve these IDs for this composition. */
${custom}
typedef struct { const cui_theme *theme; const cui_questionnaire_state *state; } choice_content;
static void named_choice(cui_context *ui, cui_id id,
        const cui_questionnaire_choice_view *view, void *user) {
    const choice_content *content = user;
    const cui_questionnaire_choice *choice = &content->state->items[view->item].choices[view->choice];
    cui_text(ui, choice->label, content->theme->font_size, content->theme->text);
    (void)cui_questionnaire_choice_description_ex(ui, id, content->theme, choice->description,
        (cui_questionnaire_options){.size = view->size, .design_size = view->design_size,
            .density = view->design_size ? content->theme->font_size / 16 : 0},
        (cui_questionnaire_text_options){.policy = ${policy}${choiceRefine}});
}
void draw_named_question(cui_context *ui, const cui_theme *theme,
        cui_questionnaire_state *state, cui_questionnaire_input_state *input) {
    if (!state || !state->initialized || state->current >= state->count) return;
    size_t item = state->current;
    const cui_questionnaire_item *definition = &state->items[item];
    if (definition->choice_count > 3) return; /* This sample reserves three choice IDs. */
    choice_content content = {theme, state};
    cui_questionnaire_labels labels = {.fields = CUI_QUESTIONNAIRE_LABEL_REQUIRED,
        .required = cui_string("Bitte wählen Sie eine Antwort.")};
    cui_questionnaire_options base = {.labels = &labels,
        .design_size = (cui_design_size)${Number($('design-size').value)},
        .render_content = named_choice, .render_user = &content};
    cui_questionnaire_text_options text = {.policy = ${policy}};
${refine}
    if (!cui_questionnaire_begin(ui, 100, theme, state, base)) return;
    if (cui_questionnaire_item_begin(ui, 101, state, item, base)) {
        (void)cui_questionnaire_title_ex(ui, 102, theme, state, item, base, text);
${localized}
        (void)cui_questionnaire_description_ex(ui, 103, theme, state, item, base, text);
        if (cui_questionnaire_choices_begin(ui, 104, state, item, base)) {
            for (size_t i = 0; i < definition->choice_count; ++i)
                (void)cui_questionnaire_choice_control(ui, 200 + i, theme, state, item, i, base);
            cui_questionnaire_part_end(ui);
        }
        if (definition->input && input)
            (void)cui_questionnaire_input_control(ui, 105, theme, state, item, input, NULL, base);
        text.fields = 0;
${error}
        (void)cui_questionnaire_error_ex(ui, 106, theme, state, item, base, text);
        cui_questionnaire_part_end(ui);
    }
    if (cui_questionnaire_actions_begin(ui, 107, state, base)) {
        (void)cui_questionnaire_action_control(ui, 108, theme, state,
            CUI_QUESTIONNAIRE_NEXT, (cui_str){0}, base);
        (void)cui_questionnaire_action_control(ui, 109, theme, state,
            CUI_QUESTIONNAIRE_FINISH, (cui_str){0}, base);
        cui_questionnaire_part_end(ui);
    }
    cui_questionnaire_end(ui);
}`;
}
function questionnaireProgressUsage(mode){
 if(!mode)return null;
 const custom=mode===3?`static void progress_child(cui_context *ui, cui_id id,
        const cui_questionnaire_progress_view *view, void *user) {
    progress_text *storage = user;
    cui_begin_box(ui, id, (cui_box){.row = true, .gap = 8, .align_y = CUI_ALIGN_CENTER});
    cui_text_ex(ui, cui_string(storage->visible), view->font_size,
                view->color, view->line_height, view->style);
    cui_color track = view->color; track.a = 32;
    cui_begin_box(ui, 0, (cui_box){.width = 96, .height = 4, .background = track});
    cui_begin_box(ui, 0, (cui_box){.width = view->total ? 96.f * (float)view->current / (float)view->total : 0,
                                  .height = 4, .background = view->color});
    cui_end_box(ui); cui_end_box(ui); cui_end_box(ui);
}
`:'';
 const refinement=mode===2?`    p.fields |= CUI_QUESTIONNAIRE_PROGRESS_VISIBLE;
    p.visible = (cui_str){storage->visible, (size_t)b};`:mode===3?`    p.render_child = progress_child;
    p.render_user = storage;`:mode===4?`    p.text = (cui_questionnaire_text_refinement){
        .fields = CUI_QUESTIONNAIRE_TEXT_SIZE | CUI_QUESTIONNAIRE_TEXT_LINE_HEIGHT |
                  CUI_QUESTIONNAIRE_TEXT_STYLE,
        .font_size = 18, .line_height = 28, .style = {.weight = CUI_TEXT_WEIGHT_NORMAL}};`:'';
 return `#include <cui/cui_questionnaire_progress.h>
#include <stdio.h>
/* Retain storage through completed-frame draw/semantic consumption. */
typedef struct { char label[96], visible[48]; } progress_text;
${custom}
bool draw_progress(cui_context *ui, cui_id id, const cui_theme *theme,
                   const cui_questionnaire_state *state, progress_text *storage) {
    size_t position = cui_questionnaire_position(state);
    size_t current = position == SIZE_MAX ? 0 : position + 1;
    size_t total = cui_questionnaire_total(state);
    int a = snprintf(storage->label, sizeof storage->label, "Frage %zu von %zu", current, total);
    int b = snprintf(storage->visible, sizeof storage->visible, "%zu / %zu", current, total);
    if (a < 0 || (size_t)a >= sizeof storage->label || b < 0 || (size_t)b >= sizeof storage->visible)
        return false;
    cui_questionnaire_progress_options p = {
        .fields = CUI_QUESTIONNAIRE_PROGRESS_LABEL, .label = {storage->label, (size_t)a}};
${refinement}
    return cui_questionnaire_progress_ex(ui, id, theme, state,
                                          (cui_questionnaire_options){0}, p);
}`;
}
const canvas = $('preview'), ctx = canvas.getContext('2d');
const iconLayoutControl=document.createElement('select');iconLayoutControl.id='icon-layout';
iconLayoutControl.hidden=true;iconLayoutControl.setAttribute('aria-label','Icon box styling');
for(const [value,label] of [['0','Default icon box'],['1','Padding 4px'],['2','Padding 24px floor'],['3','Maximum width 8px'],['4','Follow parent text']]){
 const option=document.createElement('option');option.value=value;option.textContent=label;iconLayoutControl.append(option);
}
$('icon-size').after(iconLayoutControl);iconLayoutControl.addEventListener('change',requestFrame);

for(const [id,label,choices] of [
 ['date-appearance','DatePicker trigger appearance',[['0','Outline'],['1','Minimal']]],
 ['tooltip-preview','Tooltip example',[['0','Text'],['1','Text and shortcut'],['2','Custom content'],['3','Managed group'],['4','Larger type and shortcut'],['5','Centered larger text']]],
 ['hover-policy','HoverCard dismissal',[['0','Legacy hover/focus'],['1','Tap toggle · conservative outside tap'],['2','Tap toggle · outside release']]],
 ['hover-preview','HoverCard content',[['0','Compact profile'],['1','Wrapped bio'],['2','Near bottom edge'],['3','Profile action'],['4','Profile in a dialog']]],
 ['hover-appearance','HoverCard panel style',[['0','Legacy panel'],['1','Themed panel'],['2','Bare panel'],['3','Custom panel']]],
 ['hover-anchor','HoverCard panel anchor',[['0','Auto flip'],...hoverCardAnchors.map(([,name],i)=>[String(i+1),name])]],
 ['spinner-size','Spinner size',[['12','Extra small · 12px'],['14','Small · 14px'],['16','Medium · 16px'],['24','Large · 24px'],['64','Custom · 64px']]],
 ['spinner-icon','Spinner icon',[['0','Loader'],['1','Loader circle'],['2','Arrow right'],['3','Custom SVG']]],
 ['spinner-color','Spinner color',[['0','Theme foreground'],['1','Custom pink'],['2','Transparent']]],
 ['spinner-easing','Spinner easing',[['0','Source ease in out'],['1','Linear'],['2','Quarter turn'],['3','Negative −0.75 turns'],['4','Extra 1.25 turns'],['5','Shifted linear +0.25'],['6','Reject NaN'],['7','Reject +Infinity'],['8','Reject −Infinity']]],
 ['spinner-sizing','Spinner size identity',[['0','Legacy pixels'],['1','Named XS'],['2','Named S'],['3','Named M'],['4','Named L'],['5','Custom pixels']]],
 ['spinner-rem','Spinner rem size',[['0','Default rem (16px)'],['16','Rem · 16px'],['20','Rem · 20px'],['32','Rem · 32px']]],
]){
 const control=document.createElement('select');control.id=id;control.hidden=true;control.setAttribute('aria-label',label);
 for(const [value,name] of choices){const option=document.createElement('option');option.value=value;option.textContent=name;control.append(option);}
 if(id==='spinner-size'||id==='spinner-rem')control.value='16';
 $('text-weight').after(control);control.addEventListener('change',requestFrame);
}

const textPaintControl=document.createElement('select');
textPaintControl.id='text-paint';textPaintControl.setAttribute('aria-label','Typography paint');
textPaintControl.hidden=true;
for(const [value,label] of [['0','Solid text'],['1','Linear gradient paragraph'],['2','Linear gradient heading'],
                           ['3','Mixed Arabic and English'],['4','Mixed Arabic and English gradient'],
                           ['5','Vertical gradient per line']]){
 const option=document.createElement('option');option.value=value;option.textContent=label;textPaintControl.append(option);
}
$('text-weight').after(textPaintControl);
const textAlignmentControl=document.createElement('select');
textAlignmentControl.id='text-alignment';
textAlignmentControl.setAttribute('aria-label','Paragraph alignment');
textAlignmentControl.hidden=true;
for(const [value,label] of [['-1','Default alignment'],['0','Left'],['1','Center'],
                            ['2','Right'],['3','Start'],['4','End']]){
 const option=document.createElement('option');option.value=value;option.textContent=label;textAlignmentControl.append(option);
}
const textWrapControl=document.createElement('select');
textWrapControl.id='text-wrap';textWrapControl.setAttribute('aria-label','Paragraph wrapping');
textWrapControl.hidden=true;
for(const [value,label] of [['0','Word wrap'],['2','Wrap anywhere'],['1','No soft wrap']])
 textWrapControl.add(new Option(label,value));
const textLineHeightControl=document.createElement('select');
textLineHeightControl.id='text-line-height';textLineHeightControl.setAttribute('aria-label','Typography line height');
textLineHeightControl.hidden=true;
for(const [value,label] of [['0','Default line height'],['1','Tight · 1×'],['1.5','Relaxed · 1.5×'],['2','Loose · 2×']])
 textLineHeightControl.add(new Option(label,value));
const textTrackingControl=document.createElement('select');
textTrackingControl.id='text-tracking';
textTrackingControl.setAttribute('aria-label','Letter spacing');
textTrackingControl.hidden=true;
for(const [value,label] of [['0','Natural spacing'],['-0.5','Tight · −0.5px'],['1','Wide · 1px'],['3','Wider · 3px'],['6','Display · 6px']])
 textTrackingControl.add(new Option(label,value));
textPaintControl.after(textAlignmentControl,textWrapControl,textLineHeightControl,textTrackingControl);
const textProfileLink=document.createElement('a');
textProfileLink.id='text-profile';
textProfileLink.hidden=true;
textTrackingControl.after(textProfileLink);
function syncTextProfileLink(){
 const typography=selected.name==='Theme'||selected.name==='TextView';
 textProfileLink.hidden=!optionalShapedText||(!typography&&!shapedTextRequested);
 if(textProfileLink.hidden)return;
 const address=new URL(location.href);
 if(shapedTextRequested)address.searchParams.delete('text');
 else address.searchParams.set('text','shaped');
 textProfileLink.href=address.href;
 textProfileLink.textContent=shapedTextRequested?'Use Canvas text':'Try shaped text';
}
// Preserve the C weight IDs when mapping to the browser's numeric scale.
const textWeights = [
 [400,'NORMAL'], [500,'MEDIUM'], [600,'SEMIBOLD'], [700,'BOLD'],
 [100,'THIN'], [200,'EXTRA_LIGHT'], [300,'LIGHT'], [800,'EXTRA_BOLD'], [900,'BLACK'],
];
const textFamilyControl=$('text-family');
const shapedItalicAssets='__CUI_SHAPED_ITALIC_ASSETS__';
const bundledTextFamilies={4:'Geist',5:'Geist Mono'};
const notoSansFace='Noto Sans Width Demo';
const loadedBundledTextFamilies=new Set();
const monoFallback='ui-monospace, SFMono-Regular, Menlo, Consolas, monospace';
const canvasFamilies={
 1:'Arial, Helvetica, sans-serif',
 2:'Georgia, Times New Roman, serif',
 3:monoFallback,
 4:`"${bundledTextFamilies[4]}", system-ui, sans-serif`,
 5:`"${bundledTextFamilies[5]}", ${monoFallback}`,
 [notoSansFamily]:`"${notoSansFace}", system-ui, sans-serif`,
 [notoSansCondensedFamily]:`"${notoSansFace}", system-ui, sans-serif`,
};
function addTextFamily(id,name){
 const option=document.createElement('option');
 option.value=id;option.textContent=name;option.disabled=true;textFamilyControl.append(option);
 return option;
}
for(const [id,name] of Object.entries(bundledTextFamilies)){
 const option=addTextFamily(id,name);
 // Admit the family only after its actual face is loaded so Core never caches fallback widths.
 document.fonts?.load(`16px "${name}"`).then(faces=>{
  if(!faces.some(face=>face.status==='loaded'))return;
  option.disabled=false;
  loadedBundledTextFamilies.add(Number(id));
  if(id==='5'&&!shapedFonts&&selected?.name==='TextView'&&$('text-view-reading-type').checked)requestFrame();
 },()=>{});
}
function loadWidthDemoFont(){
 if(shapedFonts)return;
 if(textFamilyControl.querySelector(`option[value="${notoSansFamily}"]`))return;
 const regular=addTextFamily(notoSansFamily,'Noto Sans');
 const condensed=addTextFamily(notoSansCondensedFamily,'Noto Sans Condensed');
 document.fonts?.load(`16px "${notoSansFace}"`).then(faces=>{
  if(!faces.some(face=>face.status==='loaded'))return;
  regular.disabled=false;
  // Require real width variation on both the visible and gradient-mask contexts.
  const measure=(target,family)=>{
   setCanvasFont(target,32,0,false,false,family);
   return target.measureText('WiiW: Build with CUI').width;
  };
  const drawing=document.createElement('canvas').getContext('2d');
  const mask=typeof OffscreenCanvas==='function'?new OffscreenCanvas(1,1).getContext('2d'):null;
  if([drawing,mask].every(target=>target&&measure(target,notoSansCondensedFamily)<
                                           measure(target,notoSansFamily)))
   condensed.disabled=false;
 },()=>{});
}
function typographyUsage(){
 if(selected?.name!=='Theme')return;
 const weight='CUI_TEXT_WEIGHT_'+(textWeights[Number($('text-weight').value)]?.[1]??'NORMAL');
 const usage=themeTypographySnippet(Number(textFamilyControl.value),Number($('text-size').value),
                                    weight,$('text-italic').checked,textPaintControl.value,textAlignmentControl.value,
                                    Number(textLineHeightControl.value),textWrapControl.value,Number(textTrackingControl.value));
 if($('snippet').textContent!==usage)$('snippet').textContent=usage;
}
function syncShapedTypography(){
 if(!shapedFonts||selected?.name!=='Theme')return;
 const family=Number(textFamilyControl.value),italic=$('text-italic'),weight=$('text-weight');
 const hasItalic=!!wasm.gallery_font_weights(family,1);
 $('text-italic-control').hidden=!hasItalic;
 if(!hasItalic)italic.checked=false;
 const weights=wasm.gallery_font_weights(family,Number(italic.checked));
 for(const option of weight.options)option.disabled=!(weights&(1<<Number(option.value)));
 if(weight.selectedOptions[0]?.disabled)weight.value='0';
 weight.hidden=weights===1;
}

const decoder = new TextDecoder(), encoder = new TextEncoder();
const publicTextDecoder = new TextDecoder('utf-8',{ignoreBOM:true});
const textBaselineOffsets=new Map();
function setCanvasFont(target,size,weight=0,italic=false,monospace=false,familyId=0){
 const family=canvasFamilies[familyId]||(monospace?monoFallback:'system-ui');
 target.font=`${italic?'italic ':''}${textWeights[weight]?.[0]??400} ${size}px ${family}`;
 const stretch=familyId===notoSansCondensedFamily?'condensed':'normal';
 if(target.fontStretch!==undefined&&target.fontStretch!==stretch)target.fontStretch=stretch;
}
function canvasFontMetrics(size,weight=0,italic=false,monospace=false,familyId=0){
 if(!Number.isFinite(size)||size<=0)return null;
 setCanvasFont(ctx,size,weight,italic,monospace,familyId);
 const metrics=ctx.measureText('');
 const ascent=metrics.fontBoundingBoxAscent,descent=metrics.fontBoundingBoxDescent,lineHeight=size*1.25;
 if(!Number.isFinite(ascent)||!Number.isFinite(descent)||!Number.isFinite(lineHeight)||ascent<0||descent<0||ascent+descent<=0||lineHeight<=0)return null;
 return [ascent,descent,lineHeight];
}
function textBaselineOffset(size,weight=0,italic=false,monospace=false,familyId=0){
 const key=`${size}:${weight}:${Number(italic)}:${Number(monospace)}:${familyId}`;
 if(textBaselineOffsets.has(key))return textBaselineOffsets.get(key);
 const metrics=canvasFontMetrics(size,weight,italic,monospace,familyId);
 const offset=metrics?(metrics[2]-metrics[0]-metrics[1])/2+metrics[0]:null;
 textBaselineOffsets.set(key,offset);return offset;
}
const bitmapCache=new Map();let bitmapCacheBytes=0;
function cacheBitmap(key,bitmap,bytes){
 if(bytes>16*1024*1024)return;
 while(bitmapCache.size>=64||bitmapCacheBytes+bytes>16*1024*1024){
  const oldest=bitmapCache.keys().next().value,entry=bitmapCache.get(oldest);
  bitmapCacheBytes-=entry.bytes;bitmapCache.delete(oldest);
 }
 bitmapCache.set(key,{bitmap,bytes});bitmapCacheBytes+=bytes;
}
function paintBitmap(i,x,y,w,h,radii,target=ctx){
 const field=n=>wasm.gallery_bitmap(i,n),pointer=wasm.gallery_bitmap_pixels(i);
 const bw=field(0),bh=field(1),stride=field(2);let sx=field(3),sy=field(4),sw=field(5),sh=field(6);
 if(!pointer||!bw||!bh||stride<bw*4||!sw||!sh)return;
 const gray=field(8),tinted=field(9),tint=tinted?[field(10),field(11),field(12),field(13)]:[255,255,255,255];
 const key=[pointer,bw,bh,stride,wasm.gallery_bitmap_revision(i,1),wasm.gallery_bitmap_revision(i,0),gray,...tint].join(':');
 let bitmap=bitmapCache.get(key)?.bitmap;
 if(!bitmap){
  const source=new Uint8Array(wasm.memory.buffer,pointer,stride*bh),pixels=new Uint8ClampedArray(bw*bh*4);
  for(let row=0;row<bh;row++)for(let col=0;col<bw;col++){
   const at=row*stride+col*4,to=(row*bw+col)*4;
   const shade=gray?Math.round(.2126*source[at]+.7152*source[at+1]+.0722*source[at+2]):0;
   for(let channel=0;channel<3;channel++)pixels[to+channel]=Math.floor((gray?shade:source[at+channel])*tint[channel]/255);
   pixels[to+3]=Math.floor(source[at+3]*tint[3]/255);
  }
  bitmap=document.createElement('canvas');bitmap.width=bw;bitmap.height=bh;
  bitmap.getContext('2d').putImageData(new ImageData(pixels,bw,bh),0,0);
  cacheBitmap(key,bitmap,pixels.length);
 }
 // Isolate a crop before scaling so filtering cannot bleed excluded texels.
 if(sx!==0||sy!==0||sw!==bw||sh!==bh){
  const cropKey=`crop:${key}:${sx}:${sy}:${sw}:${sh}`,cw=Math.max(1,Math.ceil(sw)),ch=Math.max(1,Math.ceil(sh));
  let cropped=bitmapCache.get(cropKey)?.bitmap;
  if(!cropped){cropped=document.createElement('canvas');cropped.width=cw;cropped.height=ch;const cropCtx=cropped.getContext('2d');cropCtx.imageSmoothingEnabled=false;cropCtx.drawImage(bitmap,sx,sy,sw,sh,0,0,cw,ch);cacheBitmap(cropKey,cropped,cw*ch*4);}
  bitmap=cropped;sx=0;sy=0;sw=cw;sh=ch;
 }
 target.save();target.beginPath();target.roundRect(x,y,w,h,radii);target.clip();target.globalAlpha=field(7);
 target.imageSmoothingEnabled=true;target.imageSmoothingQuality='high';target.drawImage(bitmap,sx,sy,sw,sh,x,y,w,h);target.restore();
}
const stories = {Button:0,Checkbox:1,Switch:2,Toggle:3,Radio:4,Slider:5,Input:6,Label:7,Badge:8,Progress:9,Theme:11,Alert:12,Avatar:13,Bubble:14,Empty:15,GroupBox:16,Kbd:17,Skeleton:18,Spinner:19,Accordion:20,Collapsible:21,Tabs:22,Tooltip:23,HoverCard:24,Editor:25,VirtualList:26,Dock:27,Plot:28,Calendar:29,List:30,Select:31,Menu:32,NumberInput:33,Pagination:34,Rating:35,Stepper:36,Combobox:37,'Focus Trap':38,Clipboard:39,DatePicker:40,TimeField:41,ColorPicker:42,Tree:43,Scrollable:44,DataTable:45,Table:46,Dialog:48,AlertDialog:49,Sheet:50,Popover:51,DropdownButton:52,Form:53,'Input Group':54,OtpInput:55,Tag:56,Marker:57,Notification:58,Shimmer:59,Message:60,MessageScroller:61,Image:62,Attachment:63,DescriptionList:64,StatusBar:65,Resizable:66,Icon:67,Toolbar:68,TitleBar:69,Sidebar:70,Textarea:71,Settings:72,Carousel:73,Command:74,'Root View':75,TextView:76,Chart:77,Speech:78,Questionnaire:79,Video:81,VideoPlayer:82};
const modelStories = new Set(['Focus Trap']);
function datePickerLocale(){
 const names=['EN_US','EN_GB','IT','FR','DE','ES','JA'],locale=Number($('date-locale').value);
 return locale<0?'NULL':`cui_date_locale_builtin(CUI_DATE_LOCALE_${names[locale]})`;
}
function datePickerPattern(){return ['', '%d %b %Y', '%B %d, %Y'][Number($('date-display-pattern').value)];}
const dateTypographySnippet=`    /* Register family 2 with your font provider. */
    cui_begin_box(ui, 0, (cui_box){0});
    cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
        .font_size = 18, .line_height = 24,
    });
`;
function designSizeToken(){
 const sizes=['INHERIT','XS','SM','BASE','MD','LG','XL','2XL','3XL','4XL','5XL','6XL','7XL','8XL','9XL'];
 return 'CUI_DESIGN_'+sizes[Number($('design-size').value)];
}
function datePickerPresentation(pattern){
 return `(cui_date_picker_presentation_v1){${pattern?`.pattern = cui_string("${pattern}"), `:''}
            .design_size = ${designSizeToken()}, .minimal = ${$('date-appearance').value==='1'}}`;
}
function datePickerWidth(width){
 const preferred=$('date-display-pattern').value==='2'?320:280;
 const available=`(${width} - (${width} < 400 ? 24 : 48))`;
 return `${available} > ${preferred} ? ${preferred} : ${available}`;
}
const datePopupCopy = `static void copy_popup(void *user, const cui_date_picker_popup_event *event) {
    *(cui_date_picker_popup_event *)user = *event;
}`;
function dateCursorUsage(cursor,trigger,clear=false){
 if(!cursor)return '';
 return `
    (void)cui_set_cursor(ui, cui_id_from(ui, "${trigger}"), CUI_CURSOR_${cursor});${clear?`
    (void)cui_set_cursor(ui, cui_id_from(ui, "clear-date"), CUI_CURSOR_${cursor});`:''}`;
}
function datePickerSnippet(entry,range,typography,cursor){
 const calendar=`{.first_weekday = 1, .cell_size = 28${range?", .range = true":""}, .locale = ${datePickerLocale()}}`;
 const dateEntry=entry?`
    const cui_calendar_options calendar = ${calendar};
    cui_date_entry_options input = {.calendar = calendar,
        .width = ${datePickerWidth("viewport.w")}, .design_size = ${designSizeToken()}};
    input.calendar.disabled = disabled;
    cui_date_entry_result edit = ${range?"cui_date_range_entry":"cui_date_entry"}(ui,
        cui_id_from(ui, "date-entry"), theme, cui_string("${range?"Date range text":"Date text"}"),
        ${range?"selection":"&selection->start"}, input, (cui_date_selection_handler){0});
    if (edit.changed)
        cui_calendar_init(&state->calendar, selection->start);
`:'';
 return `#include "cui/cui_picker_events.h"

${datePopupCopy}

/* Initialize state with cui_date_picker_init and retain it across frames. */
void render_date(cui_context *ui, const cui_theme *theme, cui_date_picker_state *state,
                 cui_date_selection *selection, cui_rect viewport, bool disabled,
                 cui_date_picker_popup_event *last_popup) {
${typography?dateTypographySnippet:''}${dateEntry}
    cui_date_picker_present_scrollable_v1(ui, cui_id_from(ui, "date"), theme, cui_string("${range?"Date range":"Date"}"),
        state, selection, (cui_date_picker_options){
            .calendar = ${entry?'calendar':calendar},
            .viewport = viewport, .disabled = disabled,
            .width = ${datePickerWidth("viewport.w")}},
        (cui_date_picker_calendar_options){.presentation = {
            .month_toggle = true, .neighboring_days = true}},
        ${datePickerPresentation(datePickerPattern())}, NULL,
        (cui_date_picker_handlers){.popup = {copy_popup, last_popup}});${dateCursorUsage(cursor,'date')}
${typography?'    cui_end_box(ui);\n':''}}`;
}
function dateTimeSnippet(seconds,twelve,clear,typography,cursor){
 const date=datePickerPattern();
 const clock=twelve?(seconds?'%I:%M:%S %p':'%I:%M %p'):(seconds?'%T':'%R');
 const style=datePickerPresentation(date?`${date} · ${clock}`:'');
 return `#include "cui/cui_date_time_picker.h"

static void copy_appointment(void *user, const cui_date_time_picker_change *change) {
    *(cui_date_time_value *)user = change->value;
}

${datePopupCopy}

/* One owner UI context; retain state/value, and submit once per frame. */
void render_date_time(cui_context *ui, const cui_theme *theme,
                      float width, float height, bool disabled,
                      cui_date_time_value *appointment,
                      cui_date_picker_popup_event *last_popup) {
${typography?dateTypographySnippet:''}    static cui_date_time_picker_state state;
    static cui_date_time_value value = {{2026, 10, 12}, {9, 30, 0}};
    static bool initialized;
    if (!initialized) {
        cui_date_time_picker_init(&state, cui_id_from(ui, "date-time-popup"), value.date);
        initialized = true;
    }
    const cui_date_time_preset presets[] = {
        {.id = cui_id_from(ui, "launch"), .label = cui_string("Launch day"),
         .date = {2026, 11, 5}},
        {.id = cui_id_from(ui, "review"), .label = cui_string("Timed review"),
         .date = {2026, 12, 18}, .has_time = true, .time = {23, 15, 30}},
    };
    cui_date_time_picker_present_scrollable_v1(ui, cui_id_from(ui, "date-picker"), theme,
        cui_string("Date and time"), &state, &value,
        (cui_date_time_picker_options){
            .picker = {.calendar = {.first_weekday = 1, .cell_size = 28,
                .locale = ${datePickerLocale()}},
                .viewport = {0, 0, width, height}, .disabled = disabled,
                .width = ${datePickerWidth("width")}},
            .calendar = {.presentation = {.month_toggle = true, .neighboring_days = true}},
            .precision = ${seconds?'CUI_DATE_TIME_SECOND':'CUI_DATE_TIME_MINUTE'},
            .twelve_hour = ${twelve}, .default_time = {9, 30, 0},
            .presets = presets, .preset_count = 2,
            .clear_id = cui_id_from(ui, "clear-date"), .clear_label = cui_string("Clear date"),
            .cleanable = ${clear},
            .delete_policy = ${clear?'CUI_DATE_PICKER_DELETE_SCOPE':'CUI_DATE_PICKER_DELETE_OFF'}},
        ${style}, NULL,
        (cui_date_time_picker_handlers){
            .selection = {appointment ? copy_appointment : NULL, appointment},
            .popup = {last_popup ? copy_popup : NULL, last_popup}});${dateCursorUsage(cursor,'date-picker',clear)}
    /* Single civil date/time: no timezone/range. Empty date has year == 0.
       Same-day selection confirms; changed day stays open for time editing.
       The popup scrolls in short windows. Pass a scrollbar style to override the theme. */
${typography?'    cui_end_box(ui);\n':''}}`;}
function dateActionsSnippet(clear,typography,cursor){
 const style=datePickerPresentation(datePickerPattern());
 return `#include "cui/cui_date_picker_actions.h"

static void count_date_changes(void *user,
                               const cui_date_picker_actions_change *change) {
    (void)change; /* Copy change->value to use the new date or range. */
    ++*(unsigned *)user;
}

${datePopupCopy}

/* Retain state/value across frames; call once per frame on the owner thread. */
void render_date_actions(cui_context *ui, const cui_theme *theme,
                         float width, float height, bool disabled,
                         unsigned *change_count, cui_date_picker_popup_event *last_popup) {
${typography?dateTypographySnippet:''}    static cui_date_picker_actions_state state;
    static cui_date_picker_value value = {.dates = {.start = {2026, 10, 12}}};
    static bool initialized;
    if (!initialized) {
        cui_date_picker_actions_init(&state, cui_id_from(ui, "date-popup"),
                                      value.dates.start);
        initialized = true;
    }
    const cui_date_picker_preset presets[] = {
        {.id = cui_id_from(ui, "launch"), .label = cui_string("Launch day"),
         .value = {.dates = {.start = {2026, 11, 5}}}},
        {.id = cui_id_from(ui, "review"), .label = cui_string("Review day"),
         .value = {.dates = {.start = {2026, 12, 18}}}},
    };
    cui_date_picker_actions_present_scrollable_v1(ui, cui_id_from(ui, "date-picker"), theme,
        cui_string("Date"), &state, &value,
        (cui_date_picker_actions_options){
            .picker = {.calendar = {.first_weekday = 1, .cell_size = 28,
                .locale = ${datePickerLocale()}},
                .viewport = {0, 0, width, height}, .disabled = disabled,
                .width = ${datePickerWidth("width")}},
            .calendar = {.presentation = {.month_toggle = true,
                                           .neighboring_days = true}},
            .presets = presets, .preset_count = 2,
            .clear_id = cui_id_from(ui, "clear-date"),
            .clear_label = cui_string("Clear date"), .cleanable = ${clear},
            .delete_policy = ${clear?'CUI_DATE_PICKER_DELETE_SCOPE':'CUI_DATE_PICKER_DELETE_OFF'}},
        ${style}, NULL,
        (cui_date_picker_actions_handlers){
            .selection = {change_count ? count_date_changes : NULL, change_count},
            .popup = {last_popup ? copy_popup : NULL, last_popup}});${dateCursorUsage(cursor,'date-picker',clear)}
    /* Consume value.dates in application code. Empty dates have year == 0.
       The popup scrolls in short windows and inherits the theme scrollbar style.
       For an open modal popup, dismiss before clicking its outside clear button. */
${typography?'    cui_end_box(ui);\n':''}}`;}
const attachmentSlotsUsage = '__CUI_ATTACHMENT_SLOTS__';
const responsiveFormUsage = `/* available_width is the container's inner width in logical pixels. */
cui_responsive layout = cui_responsive_query(available_width, NULL);
cui_begin_box(ui, scope_id, (cui_box){.width = available_width, .fixed_width = true});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE |
              CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.family = 2}, /* Use a family registered with your host. */
    .font_size = 24, .line_height = 29,
});
cui_form(ui, id, &theme, fields, count,
    (cui_form_options){.width = -1, .label_width = 184,
        .horizontal_labels = cui_responsive_fits(layout, 184, 232, 12),
        .name = cui_string("Profile"), .render_footer = draw_save_button});
cui_end_box(ui);`;
const snippets = {
 Button:'cui_button_focus_ex(ui, id, &theme, label,\n    (cui_button_options){\n        .variant = CUI_BUTTON_PRIMARY,\n        .size = CUI_CONTROL_SMALL\n    }, CUI_BUTTON_FOCUS_VARIANT);',
 Checkbox:'cui_checkbox_ex(ui, id, &theme, label, &state,\n    (cui_checkbox_options){.size = CUI_CONTROL_SMALL,\n                           .required = true});',
 Switch:'cui_switch_ex(ui, id, &theme, label, &enabled,\n    &spring, (cui_switch_options){.now_seconds = now});',
 Toggle:'cui_toggle_group_ex(ui, group_id, &theme,\n    items, selected, 3, options);',
 Radio:"/* Retain selected, navigation, motion and priority_hint_state between frames. */\ncui_radio_group_item choices[] = {\n    {cui_id_from(ui, \"standard\"), cui_string(\"Standard\"), false},\n    {cui_id_from(ui, \"priority\"), cui_string(\"Priority\"), false}};\nconst cui_radio_tooltip priority_hint = {\n    .id = cui_id_from(ui, \"priority-hint\"),\n    .state = &priority_hint_state,\n    .text = cui_string(\"Track your package online\"),\n    .options = {.viewport = viewport, .side = CUI_POPUP_RIGHT,\n                .width = 220, .gap = 8, .open_delay = .35f}};\ncui_radio_group_content content[] = {\n    {.description = cui_string(\"Arrives in four business days\"), .max_width = 205},\n    {.description = cui_string(\"Arrives Wednesday with tracked delivery\"),\n     .max_width = 205, .tooltip = &priority_hint}};\ncui_radio_group_present_with_content(\n    ui, id, &theme, choices, 2, &selected, &navigation,\n    (cui_radio_group_options){.name = cui_string(\"Delivery\"),\n        .vertical = true, .design_size = CUI_DESIGN_BASE},\n    (cui_radio_group_presentation){.motion = &motion,\n        /* Optional: Tab to this group before controls at the default index. */\n        .custom_tab_index = true, .tab_index = -2}, content, 2,\n    (cui_selection_handler){0});\n/* Schedule nonzero motion.next_wake_seconds on the host frame clock. */",
 Slider:'cui_slider(ui, id, &theme,\n    cui_string("Volume"),\n    &value, 0, 100, 1, false);',
 Input:'/* Submit inside the parent whose width the field should follow. */\ncui_input_ex(ui, id, &theme, label, edit,\n    &state, (cui_input_options){.size = CUI_INPUT_SMALL,\n                                .width = -1});',
 Tag:'cui_tag(ui, id, &theme, cui_string("Workspace"), options);\n/* Rich children use cui_begin_tag / cui_end_tag. */',
 Notification:`#include <cui/cui_status.h>

typedef struct {
    cui_notification_state stack;
    cui_notification_entry entries[8];
    cui_notification_activation_event last_activation;
    cui_notification_close_event last_close;
} workspace_notices;

bool workspace_notices_init(workspace_notices *notices) {
    notices->last_activation = (cui_notification_activation_event){0};
    notices->last_close = (cui_notification_close_event){0};
    return cui_notification_init(&notices->stack, notices->entries, 8,
        cui_notification_settings_default(), (cui_notification_host){0});
}

/* Call when a save completes on the UI thread. Pass a unique nonzero save_id. */
bool workspace_saved(workspace_notices *notices, uint64_t save_id, double now) {
    if (!save_id)
        return false;
    cui_notification note = cui_notification_default();
    note.id = (cui_notification_id){1, save_id};
    note.title = cui_string("Changes saved");
    note.message = cui_string("Your workspace is up to date.");
    note.kind = CUI_NOTIFICATION_SUCCESS;
    note.action_label = cui_string("Review");
    return cui_notification_push(&notices->stack, note, now);
}

static void record_activation(void *user, const cui_notification_activation_event *event) {
    workspace_notices *notices = user;
    notices->last_activation = *event;
}

static void record_close(void *user, const cui_notification_close_event *event) {
    workspace_notices *notices = user;
    notices->last_close = *event;
}

/* Submit after app content. Schedule next->next_wake_seconds on success. */
bool workspace_draw_notices(cui_context *ui, const cui_theme *theme,
    workspace_notices *notices, cui_rect viewport, double now, cui_notification_advance *next) {
    const cui_id stack_id = cui_id_from(ui, "workspace-notices");
    cui_begin_box(ui, cui_id_from(ui, "notice-type"), (cui_box){0});
    const bool styled = cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 20, .line_height = 28});
    const bool submitted = styled && cui_notifications_with_events(ui, stack_id, theme,
        &notices->stack, viewport, now, true,
        (cui_notification_handlers){.activation = {record_activation, notices},
                                    .close = {record_close, notices}}, next);
    cui_end_box(ui);
    return submitted;
}`,
 Marker:'cui_marker(ui, id, &theme, &state, children, count, options);\n/* Schedule the deadline from cui_base_marker. */',
 OtpInput:'cui_otp_result result = cui_otp(ui, id, &theme, &state, options);\n/* Schedule a host frame at result.next_wake_seconds. */',
 'Input Group':'cui_input_group(ui, group_id, input_id, &theme, editor, &state,\n    addons, addon_count, options);',
 Form:'/* Application owns editors, validation and callbacks. */\ncui_form(ui, id, &theme, fields, count,\n    (cui_form_options){.columns = 2,\n        .name = cui_string("Profile"),\n        .render_footer = draw_save_button});',
 Scrollable:'#include "cui/cui_scroll_events.h"\n\nif (cui_scrollable_fit_width(ui, &state, &options) &&\n    cui_scrollable_begin_keyboard_v1(ui, id, &theme, &state, options, NULL)) {\n    draw_content(ui);\n    cui_scrollable_end_ex(ui, id, &theme, &state, options);\n}',
 DataTable:'cui_data_table(ui, id, &theme, model,\n    &state, options, cell_label, draw_cell, user);',
 Table:`const cui_table_grid_column_v1 columns[] = {{.minimum = 96, .grow = 1}, {.minimum = 80}};
float cell_widths[2], table_width;
if (!cui_table_resolve_grid_v1(width, columns, 2, CUI_TABLE_GRID_OVERFLOW_V1,
        cell_widths, &table_width))
    return;

if (!cui_table_begin_ex(ui, id, &theme, (cui_table_basic_options){
        .width = table_width, .accessible_name = cui_string("Recent files"),
        .row_count = 4, .column_count = 2}))
    return;
cui_id header = cui_id_from(ui, "files-header-section");
cui_table_begin_section(ui, header, &theme, CUI_TABLE_SECTION_HEADER);
cui_set_semantic_details(ui, header, (cui_semantic_details){.parent = id});
cui_id header_id = cui_id_from(ui, "files-header");
cui_table_begin_row_ex(ui, header_id, &theme,
    (cui_table_row_options){.height = 32, .header = true,
        .parent = header, .row_index = 1,
        .custom_background = true, .background = theme.accent});
float span_width;
if (cui_table_span_width(cell_widths, 2, 0, 2, &span_width) &&
    cui_table_begin_cell_spanning_v1(ui, cui_id_from(ui, "files-heading"), &theme,
        (cui_table_cell_options){.width = span_width, .height = 32, .header = true,
            .name = cui_string("File details"), .parent = header_id, .row_index = 1,
            .column_index = 1}, 2)) {
    cui_begin_box(ui, 0, (cui_box){.row = true, .gap = 6,
        .align_y = CUI_ALIGN_CENTER, .inert = true});
    cui_badge_label_sized(ui, cui_id_from(ui, "header-badge"), &theme,
        cui_string("Workspace"), CUI_DESIGN_XS);
    cui_text(ui, cui_string("File details"), theme.font_size, theme.accent_foreground);
    cui_end_box(ui);
    cui_table_end(ui); /* Merged header */
}
cui_table_end(ui); /* Header row */
cui_table_end(ui); /* Header section */

cui_id body = cui_id_from(ui, "files-body");
cui_table_begin_section(ui, body, &theme, CUI_TABLE_SECTION_BODY);
cui_set_semantic_details(ui, body, (cui_semantic_details){.parent = id});
const char *files[] = {"Notes", "Roadmap"};
const char *sizes[] = {"12 KB", "24 KB"};
for (size_t row = 0; row < sizeof(files) / sizeof(files[0]); ++row) {
    if (!cui_push_id(ui, files[row]))
        continue;
    cui_id row_id = cui_id_from(ui, "row");
    const unsigned row_index = (unsigned)row + 2;
    cui_table_begin_row_ex(ui, row_id, &theme,
        (cui_table_row_options){.height = 32, .parent = body, .row_index = row_index,
            .custom_background = row % 2 != 0, .background = theme.muted_background});
    const cui_str labels[] = {cui_string(files[row]), cui_string(sizes[row])};
    const char *keys[] = {"name", "size"};
    const cui_table_cell_style_v1 style = {
        .fields = CUI_TABLE_CELL_STYLE_PADDING_V1 | CUI_TABLE_CELL_STYLE_BACKGROUND_V1 |
                  CUI_TABLE_CELL_STYLE_BORDER_V1 | CUI_TABLE_CELL_STYLE_CORNERS_V1,
        .padding = {12, 4, 2, 2}, .background = theme.primary,
        .border_widths = {3, 0, 0, 0}, .border = theme.focus,
        .corners = {0, 6, 0, 6}};
    for (unsigned col = 0; col < 2; ++col) {
        bool highlight = row == 0 && col == 1;
        if (cui_table_begin_cell_styled_v1(ui, cui_id_from(ui, keys[col]), &theme,
                (cui_table_cell_options){.width = cell_widths[col], .height = 32,
                    .align = col ? CUI_TABLE_ALIGN_RIGHT : CUI_TABLE_ALIGN_LEFT,
                    .name = labels[col], .parent = row_id, .row_index = row_index,
                    .column_index = col + 1}, 1, highlight ? &style : NULL)) {
            cui_text(ui, labels[col], theme.font_size, highlight ? theme.on_primary : theme.text);
            cui_table_end(ui);
        }
    }
    cui_table_end(ui); /* Body row */
    cui_pop_id(ui);
}
cui_table_end(ui); /* Body section */

cui_id footer = cui_id_from(ui, "files-footer");
const cui_table_part_style_v1 footer_style = {
    .fields = CUI_TABLE_PART_STYLE_BACKGROUND_V1 | CUI_TABLE_PART_STYLE_BORDER_V1,
    .background = theme.accent, .border = theme.focus, .border_widths = {.top = 2},
};
if (cui_table_begin_section_styled_v1(ui, footer, &theme, CUI_TABLE_SECTION_FOOTER,
        &footer_style)) {
    cui_set_semantic_details(ui, footer, (cui_semantic_details){.parent = id});
    cui_id total = cui_id_from(ui, "files-total-row");
    cui_table_begin_row_ex(ui, total, &theme,
        (cui_table_row_options){.height = 32, .parent = footer, .row_index = 4,
            .custom_background = true}); /* Transparent row over the section fill */
    cui_str summary = cui_string("2 files in this view");
    if (cui_table_span_width(cell_widths, 2, 0, 2, &span_width) &&
        cui_table_begin_cell_spanning_v1(ui, cui_id_from(ui, "files-summary"), &theme,
            (cui_table_cell_options){.width = span_width, .height = 32,
                .name = summary, .parent = total, .row_index = 4, .column_index = 1}, 2)) {
        cui_begin_box(ui, 0, (cui_box){.row = true, .gap = 10, .align_y = CUI_ALIGN_CENTER});
        cui_text(ui, summary, theme.font_size, theme.accent_foreground);
        if (cui_button_ex(ui, cui_id_from(ui, "review-files"), &theme, cui_string("Review files"),
                (cui_button_options){.size = CUI_CONTROL_XSMALL})) {
            /* Handle review using the Button's ordinary activation. */
        }
        cui_end_box(ui);
        cui_table_end(ui); /* Summary cell */
    }
    cui_table_end(ui); /* Footer row */
    cui_table_end(ui); /* Footer section */
}

cui_id caption = cui_id_from(ui, "files-caption");
cui_table_caption(ui, caption, &theme, cui_string("Workspace file review queue"));
cui_set_semantic_details(ui, caption, (cui_semantic_details){.parent = id});
cui_table_end(ui); /* Table */`,
 Dialog:dialogUsage(false),
 AlertDialog:dialogUsage(true),
 Sheet:sheetUsage(),
 Popover:'options.anchor = cui_bounds(ui, trigger);\nif (cui_surface_begin(ui, &theme, &popover, title,\n    description, options)) {\n    draw_profile(ui);\n    cui_surface_end(ui);\n}',
 Tree:`#include "cui/cui_choice.h"
#include "cui/cui_icon.h"
#include "cui/cui_tree_events.h"

cui_tree_error prepare_files(cui_tree_model *model) {
    static const cui_tree_node nodes[] = {
        {.key = 1, .label = CUI_STR("src")},
        {.key = 2, .label = CUI_STR("core.c"), .depth = 1},
        {.key = 3, .label = CUI_STR("base.c"), .depth = 1},
    };
    static bool expanded[] = {true, false, false};
    static const float heights[] = {0, 52, 0}; /* Zero uses the fallback. */
    return cui_tree_rebuild_rows(model, nodes, expanded, NULL, heights, 3);
}

static void file_row(cui_context *ui, const cui_theme *theme,
                     const cui_tree_row_info *row, void *user) {
    (void)user;
    const char *icon = row->branch ? (row->expanded ? "folder-open" : "folder")
                                   : "file-text";
    cui_id icon_id = row->row_id ^ cui_id_from(ui, "file-icon");
    cui_icon_named(ui, icon_id, theme, cui_string(icon), (cui_icon_options){
        .size = CUI_ICON_SMALL, .custom_color = true, .color = row->text_color});
    if (row->node.key == 2) {
        cui_begin_box(ui, 0, (cui_box){.gap = 2});
        cui_text(ui, row->node.label, theme->font_size, row->text_color);
        cui_text(ui, cui_string("C source"), theme->font_size * .8f, row->text_color);
        cui_end_box(ui);
    } else {
        cui_text(ui, row->node.label, theme->font_size, row->text_color);
    }
}

/* Reuse model, state, menu and menu_key across frames. Initialize menu with
 * cui_menu_tree_init. Returns the inspected row key or zero. */
cui_id draw_files(cui_context *ui, cui_id id, const cui_theme *theme,
                  cui_tree_model *model, cui_tree_state *state,
                  cui_id *selected, cui_id reveal_key, cui_str query, cui_tree_options options,
                  cui_rect viewport, cui_menu_tree_state *menu, cui_id *menu_key) {
    if (cui_tree_set_filter(model, query) != CUI_TREE_OK)
        return 0;
    if (reveal_key)
        cui_tree_reveal_item(model, state, reveal_key, options, CUI_TREE_REVEAL_CENTER, true);
    cui_tree_interaction_result result = cui_tree_present_interactions(
        ui, id, theme, model, state, selected, options,
        (cui_tree_presentation){.content = file_row}, (cui_tree_interaction_handler){0});
    if (result.context_count) {
        *menu_key = result.last_context.node_key;
        cui_rect anchor = result.last_context.has_anchor ? result.last_context.anchor
                                                        : cui_bounds(ui, id);
        cui_context_menu_open(ui, menu, cui_focused(ui), anchor);
    }
    if (!menu->overlay.open)
        return 0;
    cui_str name = cui_string("File actions");
    cui_menu_entry entry = {.id = cui_id_from(ui, "inspect"), .label = cui_string("Inspect")};
    cui_id action = 0;
    bool invoked = cui_base_menu_tree(ui, id, name, &entry, 1, &action, menu,
                                      options.disabled, options.dt, false);
    cui_menu_popup_paint(ui, theme, name, &entry, 1, menu, menu->anchor,
                         (cui_menu_tree_options){.popup = {.viewport = viewport, .width = 168}});
    return invoked ? *menu_key : 0;
}

/* Initialize selection once with cui_tree_selection_init and a cui_id array. */
cui_tree_multi_result draw_selectable_files(
    cui_context *ui, cui_id id, const cui_theme *theme,
    cui_tree_model *model, cui_tree_state *state,
    cui_tree_selection *selection, cui_tree_options options) {
    return cui_tree_present_multi(ui, id, theme, model, state, selection, options,
        (cui_tree_presentation){.content = file_row}, (cui_tree_multi_handler){0});
}

/* Keep drag zero-initialized alongside the other state. The caller applies
 * the copied plan after rendering, using the source and anchor stable keys. */
cui_tree_drop_target propose_file_move(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_tree_model *model,
    cui_tree_state *state, cui_id *selected, cui_tree_options options,
    cui_tree_drop_state *drag) {
    cui_tree_drop_result result = cui_tree_present_with_drop(
        ui, id, theme, model, state, selected, options,
        (cui_tree_presentation){.content = file_row}, (cui_tree_interaction_handler){0},
        (cui_tree_drop_options){.state = drag, .touch = true});
    return result.drop_count ? result.last_drop.target : (cui_tree_drop_target){0};
}`,
 Label:`cui_label_source(ui, &theme, (cui_label_options){
    .primary = cui_string("Workspace"),
    .secondary = cui_string("Ready to collaborate"), .has_secondary = true,
    .highlight = cui_string("workspace"),
    .semantic_id = cui_id_from(ui, "workspace-label")});

cui_begin_box(ui, cui_id_from(ui, "narrow-label"),
              (cui_box){.width = 108, .height = 66, .clip = true});
bool shown = cui_text_paragraph(ui, cui_string("Sync workspace now"),
    (cui_text_paragraph_options){.font_size = 16, .line_height = 22,
                                 .wrap = CUI_TEXT_WRAP_ANYWHERE,
                                 .paint.color = theme.text});
cui_end_box(ui);
(void)shown;

(void)cui_text_ellipsis_v2(ui, cui_id_from(ui, "filename"),
    cui_string("Workspace release notes and team review checklist.md"),
    (cui_text_ellipsis_options_v2){.width = 240, .font_size = 16,
                                  .line_height = 24, .alignment = CUI_TEXT_ALIGN_START,
                                  .paint.color = theme.text});

/* U+2028 starts another line in the same right-to-left paragraph. */
(void)cui_text_ellipsis_v2(ui, cui_id_from(ui, "rtl-preview"),
    cui_string("123\\xe2\\x80\\xa8" "مراجعة المستند"),
    (cui_text_ellipsis_options_v2){.width = 240, .font_size = 16,
                                  .line_height = 24, .alignment = CUI_TEXT_ALIGN_START,
                                  .paint.color = theme.text});

(void)cui_text_clamp(ui, cui_id_from(ui, "summary"),
    cui_string("Review workspace settings, verify shared access, and ask the team "
               "to approve the release notes."),
    (cui_text_clamp_options){.width = 240, .font_size = 16, .line_height = 24,
                             .max_lines = 2, .paint.color = theme.text});`,
 Badge:`#include "cui/cui_components.h"

/* Call during a frame; draw_content submits your button, avatar or other child. */
bool draw_unread(cui_context *ui, cui_id id, const cui_theme *theme, size_t count,
                 cui_design_size size, cui_button_content_fn draw_content, void *user) {
    cui_badge_options badge = cui_badge_defaults();
    badge.count = count;
    badge.design_size = size;
    return cui_badge_ex(ui, id, theme, badge, draw_content, user);
}`,
 Progress:'cui_progress_options options = cui_progress_defaults();\noptions.motion = &motion; // retain zero-initialized state\noptions.now_seconds = now_seconds;\ncui_progress_ex(ui, id, &theme, progress / 100.0f, 300, options);',
 Alert:'cui_alert(ui, id, &theme, (cui_alert_options){\n    .kind = CUI_ALERT_INFO,\n    .title = cui_string("Heads up"),\n    .message = cui_string("Your changes were saved"),\n    .width = 360});',
 Bubble:'cui_bubble(ui, id, &theme, (cui_bubble_options){\n    .variant = CUI_BUBBLE_SUCCESS,\n    .alignment = CUI_BUBBLE_OUTGOING,\n    .message = cui_string("Your changes were saved"),\n    .width = 360});',
 Empty:'const cui_empty_slot title = {.text = cui_string("No projects yet")};\nconst cui_empty_slot description = {.text = cui_string("Create your first project.")};\nconst cui_empty_header header = {.title = &title, .description = &description};\ncui_empty_ex(ui, id, &theme, (cui_empty_options){\n    .header = &header, .accessible_name = cui_string("Empty workspace")});\n/* content.children accepts a borrowed callback that submits native controls;\n   see the Empty guide for a complete action-button example. */',
 GroupBox:`/* Keep this value between frames. */
static bool receive_updates;
cui_begin_group_box(ui, id, &theme, cui_string("Preferences"), 320);
cui_checkbox(ui, cui_id_from(ui, "updates"), &theme, cui_string("Receive updates"),
             &receive_updates, false);
cui_end_group_box(ui);`,
 Skeleton:`/* Include the downloadable skeleton_recipes_example.h. */
static skeleton_example_state recipe;
cui_skeleton_palette palette;
cui_skeleton_palette_from_theme(&theme, &palette);
/* For an explicit built-in preset, use cui_skeleton_palette_preset_get. */
cui_skeleton_presentation style = cui_skeleton_presentation_default();
style.now_seconds = now_seconds;
style.reduced_motion = reduced_motion;
double next_wake = skeleton_example_draw(ui, "loading-sample", &theme,
    &palette, &recipe, SKELETON_EXAMPLE_PROFILE, loading, 16.0f, style);
/* Let your application set loading. Schedule next_wake on the same clock;
   zero means there is no animation to schedule. */
(void)next_wake;`,
 Spinner:'/* Retain one zero-initialized motion per spinner between frames. */\ncui_loading_motion motion = {0};\ncui_spinner_options options = cui_spinner_options_default();\noptions.now_seconds = now_seconds;\noptions.reduced_motion = reduced_motion;\ncui_loading_motion_result result;\ndouble next_wake = 0; /* Host schedules this deadline. */\nif (cui_spinner_ex(ui, id, &theme, &motion, options, &result))\n    next_wake = result.next_wake_seconds; /* Same clock domain. */\n(void)next_wake; /* Pass to the host scheduler; zero means idle. */',
 Tooltip:'/* Paint trigger before calling the tooltip. */\ncui_tooltip(ui, id, &theme, &hover, cui_string("Helpful detail"),\n    (cui_hover_options){.trigger = trigger_id, .viewport = viewport});',
 'Focus Trap':'if (cui_begin_focus_scope(ui, scope_id, true)) {\n    /* Paint focusable children here. */\n    cui_end_focus_scope(ui);\n}',
 Clipboard:`#include "cui/cui_clipboard.h"

/* Keep a zero-initialized copy_state across frames. Register the host clipboard once. */
void draw_copy_link(cui_context *ui, const cui_theme *theme, cui_clipboard_state *copy_state) {
    cui_clipboard(ui, cui_id_from(ui, "copy-link"), theme, copy_state,
        (cui_clipboard_options){
            .copy = {.value = cui_string("https://example.com/workspace"),
                     .accessibility_label = cui_string("Copy workspace link")},
            .design_size = CUI_DESIGN_BASE,
        });
}`,
 Shimmer:`cui_begin_box(ui, cui_id_from(ui, "loading-text-style"), (cui_box){0});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.weight = CUI_TEXT_WEIGHT_MEDIUM}, .line_height = 32,
});
cui_shimmer_options options = cui_shimmer_options_default();
options.font_size = 24;
cui_shimmer_text(ui, id, &theme, &shimmer, cui_string("Loading content"), options);
cui_end_box(ui);`,
 Message:'cui_message_body body = {\n    .slot = {.text = cui_string("Can you review the release notes?")},\n    .typed_bubble = true, .bubble = CUI_BUBBLE_SECONDARY};\ncui_message_options options = cui_message_options_default();\noptions.width = 360;\noptions.max_bubble_width = 280;\noptions.header.text = cui_string("Alex Morgan · 09:30");\noptions.body = &body;\noptions.body_count = 1;\noptions.footer.text = cui_string("Delivered · 09:30");\ncui_message(ui, id, &theme, options);\n/* Supply slot render callbacks for portraits and reaction controls. */',
 MessageScroller:`cui_message_scroller_options options = cui_message_scroller_options_default();
options.jump_width = 148;
options.jump_content.text = cui_string("Latest");
const cui_message_scroller_jump_style jump = {
    .surface = {.focus_mode = CUI_BUTTON_FOCUS_OUTER_RING},
    .icon = cui_string("arrow-down"),
};
cui_message_scroller_with_jump_style(ui, id, &theme, scroll_state,
    draw_message_row, user, options, &jump);`,

 Editor:'/* Retain edit, state, query and workspace; call find bar every frame. */\ncui_editor_find_bar(ui, search_id, id, &theme, &state, &search, 640, false);\ncui_editor(ui, id, &theme, cui_string("C code"), &state, cui_editor_default());',
 VirtualList:'/* Retain list and state; paint_row composes each visible item. */\ncui_virtual_list_draw(ui, id, &theme, list, &state,\n    (cui_virtual_widget_options){.scroll = {\n        .width = 640, .height = 320}, .overscan = 1},\n    paint_row, user);',
 Dock:'/* Retain dock and view; panels hold your content callbacks. */\ncui_dock_view_render(ui, id, &theme, dock, view, panels, count,\n    (cui_dock_view_options){.width = 640, .height = 400,\n        .tab_height = 32, .allow_reorder = true});',
 Plot:`/* Retain an initialized viewport across frames. */
cui_plot_viewport_options navigation = cui_plot_viewport_defaults();
navigation.pan_y = false; /* Horizontal pan, pinch on both axes. */
cui_plot_viewport_reduce_with_touch_policy(
    ui, id, &viewport, navigation, CUI_PLOT_TOUCH_YIELD_VERTICAL);
/* Project with viewport.x and viewport.y, then render into retained pixels. */
cui_plot_view(ui, id, &theme,
    &(cui_plot_view_options){.bitmap = bitmap, .axis = &axis,
        .name = cui_string("Trend")});
cui_plot_viewport_bind(ui, id, &viewport, navigation);`,
 Calendar:'/* Supply today as a host-local civil date when desired. */\ncui_calendar_ex(ui, id, &theme, &state, &selection, options,\n    (cui_calendar_presentation_options){\n        .month_toggle = true, .neighboring_days = true});',
 DatePicker:'cui_date_picker_ex(ui, id, &theme, label, &state, &selection, options,\n    (cui_date_picker_calendar_options){.presentation = {\n        .month_toggle = true, .neighboring_days = true}});',
 ColorPicker:colorPickerPopupUsage(),
 TimeField:timeFieldUsage(3),
 Combobox:'cui_combobox(ui, id, &theme, label, query,\n    items, 4, scratch, 4, &selection,\n    &popup, options);',
 NumberInput:'cui_number_input(ui, id, &theme, label,\n    &state, &value, (cui_number_options){\n        .size = CUI_NUMBER_SMALL, .step = 1});',
 Pagination:paginationUsage(3),
 Rating:ratingUsage(3,false,false,false,true),
 Stepper:'/* The callback validates and updates your owner model for next submission. */\nvoid on_step_request(void *, const cui_stepper_navigation_request *);\ncui_stepper_navigation(ui, id, &theme, steps, 3,\n    current_step, true, false,\n    (cui_stepper_navigation_handler){on_step_request, user});',
 List:'cui_list(ui, id, &theme, items, 3,\n    &selection, &state, options);',
 Select:'cui_select(ui, id, &theme, label, placeholder,\n    items, 3, &selection, &popup, options);',
 Menu:'cui_menu_tree_options options = {\n    .popup = {.viewport = viewport, .design_size = CUI_DESIGN_BASE},\n};\ncui_menu_tree(ui, id, &theme, label, entries,\n    count, &action, &state, options);',
 DropdownButton:'cui_dropdown_button_result result = cui_dropdown_button(\n    ui, container, action_id, menu_id, &theme,\n    label, menu_name, entries, count, &menu_action,\n    &menu_state, options);',
 ContextMenu:'/* Call after painting the receiving area. */\ncui_context_menu(ui, target, &theme, label,\n    entries, count, &action, &state, options);',
 Accordion:'/* Keep expanded flags in your application state. */\ncui_accordion_present(ui, id, &theme, items, 3, expanded,\n    (cui_accordion_options){.bordered = true, .collapsible = true},\n    (cui_disclosure_presentation){.width = -1, .design_size = CUI_DESIGN_BASE,\n        .joined = true}, draw_panel, user, (cui_disclosure_handler){0});',
 Collapsible:'cui_collapsible_present(ui, id, &theme, label, &open,\n    (cui_collapsible_options){0},\n    (cui_disclosure_presentation){.width = -1, .design_size = CUI_DESIGN_BASE},\n    draw_panel, user, (cui_disclosure_handler){0});',
 Tabs:'cui_tabs(ui, id, &theme, items, 3,\n    &selection, options, draw_panel, user);',
 Avatar:"/* Existing photo storage/cache remains live through rendering. */\nstatic unsigned char pixels[96 * 96 * 4];\nstatic cui_avatar_image circle;\nif (!circle.storage)\n    cui_avatar_image_init(&circle, pixels, sizeof pixels, 96);\ncui_avatar_ex(ui, id, &theme, cui_string(\"Taylor Reed\"),\n    (cui_avatar_options){.design_size = CUI_DESIGN_MD,\n        .identity_colors = true, .custom_identity_hue = true, .identity_hue = 2,\n        .image = photo, .image_state = &circle});\n/* A valid photo wins; missing pixels show named initials with the palette. */\ncui_avatar_ex(ui, cui_id_from(ui, \"anonymous\"), &theme, cui_string(\"\"),\n    (cui_avatar_options){.design_size = CUI_DESIGN_SM,\n        .anonymous_icon = true, .placeholder_name = cui_string(\"circle-check\")});\n/* For custom SVG pass .placeholder = &retained_icon_state.\n * Keep that state/mask versions alive through rendering; icons are decorative.\n * INHERIT keeps .size behavior; explicit variants and rem scale together,\n * preserving the text/diameter ratio when diameter reaches the 512px bound. */",
 Kbd:'cui_box keycap = {\n    .width = -1, .max_width = 176, .padding = 6, .radius = 8,\n    .background = theme.muted_background,\n    .border = theme.border, .border_width = 1,\n};\ncui_typography_token type = {\n    .size = 14, .line_height = 20, .align = CUI_TEXT_ALIGN_CENTER,\n    .wrap = true, .style = {.monospace = true},\n};\ncui_text_gradient_stop stops[] = {{0, theme.text}, {1, theme.accent}};\ncui_text_paint paint = {\n    .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1,\n    .stops = stops, .stop_count = 2,\n};\ncui_kbd_styled(ui, id, &theme,\n    (cui_kbd_stroke){.modifiers = CUI_MOD_ALT, .key = CUI_STR("pagedown")},\n    (cui_kbd_options){0},\n    &(cui_kbd_style){.box = &keycap, .typography = &type, .text_paint = &paint});' + `

/* binding_source wraps the application's keymap. */
cui_kbd_stroke first;
if (cui_kbd_binding_stroke(binding_source,
        (cui_kbd_binding_query){.action = refresh_action}, &first))
    cui_kbd_ex(ui, hint_id, &theme, first, (cui_kbd_options){0});`,
 Theme:themeTypographySnippet(0,24,'CUI_TEXT_WEIGHT_NORMAL',false,'0'),
 Image:'cui_image(ui, id, &state, source, loader, user, options);\n/* The host loader supplies borrowed RGBA8 frames. */',
 Attachment:'cui_attachment_child labels[] = {\n  {.kind = CUI_ATTACHMENT_TITLE, .text = cui_string("Workspace delivery review.pdf")},\n  {.kind = CUI_ATTACHMENT_DESCRIPTION, .text = cui_string("PDF document · 12.8 MB")},\n};\noptions = cui_attachment_options_default();\noptions.name = cui_string("Delivery review");\noptions.model.width = 240;\noptions.children = labels;\noptions.child_count = sizeof labels / sizeof *labels;\ncui_attachment_with_metadata(ui, id, &theme, &state, options,\n                             (cui_attachment_metadata_style){0});',
 DescriptionList:'cui_description_list(ui, id, &theme, items, count, options);',
 StatusBar:'cui_status_bar(ui, id, &theme, left, center, right, options);',
 Resizable:'cui_resizable(ui, id, &theme, &state, panels, count, options);',
 Icon:'cui_icon_set_name(&state, cui_string("bell"), NULL, NULL);\ncui_icon(ui, id, &theme, &state, options);',
 Toolbar:'cui_toolbar(ui, id, &theme, items, count, options);\n/* Items render commands, groups or an editor. */',
 TitleBar:'cui_title_bar(ui, id, &theme, &state, items, count, options);\n/* A portable host decides which window actions exist. */',
 Sidebar:'cui_sidebar(ui, id, &theme, &state, entries, count, options);\n/* Compose groups, menu items, header and footer in entry callbacks. */',
 Textarea:'cui_textarea(ui, id, &theme, cui_string("Notes"), edit,\n    &state, (cui_textarea_options){.width = 320, .rows = 4});',
 Settings:'cui_settings_state_init(&state, page_workspace, 2, search);\ncui_settings(ui, id, &theme, pages, 2, &state,\n    (cui_settings_options){.width = 800, .height = 500});',
 Carousel:carouselBasisUsage(1),
 Command:`#include <cui/cui_command_events.h>

enum { OPEN_FILE = 1 };

static cui_id action_id(void *user, cui_command_index path,
                        const cui_command_item *item) {
    (void)user;
    (void)item;
    return path.section == 0 && path.row == 0 ? OPEN_FILE : 0;
}

static size_t lookup_action(void *user, const cui_kbd_binding_query *query,
                            const cui_kbd_stroke **strokes) {
    (void)user;
    static const cui_kbd_stroke open = {CUI_MOD_ALT, CUI_STR("o")};
    if (query->action != OPEN_FILE || query->scope != CUI_KBD_BINDING_GLOBAL)
        return 0;
    *strokes = &open;
    return 1;
}

static void save_action(void *user, const cui_command_host_activation_v1 *event) {
    if (event->action == OPEN_FILE)
        ++*(unsigned *)user;
}

/* Retain state, rows and query. Run owned requests after frame completion. */
bool draw_palette(cui_context *ui, cui_id id, const cui_theme *theme,
                  cui_command_state *state, unsigned *pending_open) {
    static const cui_command_entry entries[] = {
        {.kind = CUI_COMMAND_ITEM, .item = {.label = CUI_STR("Open file")}},
    };
    const cui_command_action_host_v1 host = {
        .identify = action_id, .dispatch = save_action, .user = pending_open,
        .bindings = {.lookup = lookup_action},
    };
    return cui_command_with_actions_v1(ui, id, theme, state, entries, 1,
        cui_command_default(), (cui_command_event_handler){0}, &host).control;
}`,
 Questionnaire:`/* Application owns state, choices and render callbacks.
 * draw_choice_content has cui_questionnaire_choice_render_fn signature. */
options.render_content = draw_choice_content;
options.render_user = &theme;
if (cui_questionnaire_begin_with_keyboard(ui, root_id, &theme, &state, options,
        &(cui_questionnaire_keyboard_options){.shortcuts = CUI_QUESTIONNAIRE_SHORTCUT_OFF})) {
    cui_questionnaire_progress(ui, progress_id, &theme, &state, options);
    if (cui_questionnaire_item_begin(ui, item_id, &state, item, options)) {
        cui_questionnaire_heading(ui, heading_id, &theme, &state, item, options);
        if (cui_questionnaire_choices_begin(ui, group_id, &state, item, options)) {
            cui_questionnaire_choice_control(ui, choice_id, &theme, &state, item, choice, options);
            cui_questionnaire_part_end(ui);
        }
        cui_questionnaire_part_end(ui);
    }
    cui_questionnaire_end(ui);
}`,

 Speech:'cui_speech_init(&state, workspace, recognizer, input, on_event, user);\ncui_speech_button(ui, id, &theme, &state, options, now);\ncui_speech_waveform(ui, waveform_id, &theme, &state, waveform, now);',
 Chart:`cui_chart_options options = cui_chart_theme(config, &theme);
options.layout_mode = CUI_CHART_LAYOUT_SOURCE_POINT;
options.show_dots = true; /* Optional Line Chart markers. */
/* Resolve a two-logical-pixel outline when the bitmap is scaled. */
if (options.logical_height > 0)
    options.line_width = 2.0f * options.height / options.logical_height;
cui_chart_render_animated(ui, &state, &options);
cui_chart_with_category_fit_v1(ui, id, &state, &options, cui_string("Activity"));`,
 TextView:`#include "cui/cui_text_view.h"

typedef struct {
    char uri[256];
    cui_component_event_metadata input;
    bool pending, copy_failed;
} link_action;

static void save_link(const cui_text_view_link_event *event, void *user) {
    link_action *action = user;
    cui_str copy;
    action->copy_failed = cui_component_event_copy_utf8(
        event->uri, CUI_TEXT_VIEW_BYTE_LIMIT - 1,
        action->uri, sizeof action->uri, &copy) != CUI_COMPONENT_EVENT_COPY_OK;
    if (!action->copy_failed) {
        action->pending = true;
        action->input = event->metadata;
    }
}

/* Call once per frame. Initialize state and bounded workspace at startup.
   The host can validate and use the last saved URI after the frame. */
bool show_notes(cui_context *ui, cui_id id, const cui_theme *theme,
                cui_text_view_state *state, link_action *action) {
    return cui_text_view_with_link_events(ui, id, theme, state,
        cui_text_view_default(),
        (cui_text_view_link_handler){.fn = save_link, .user = action});
}`,
 Video:`/* The host owns decoding, playback and frame lifetime. */
cui_video_surface_options surface = {
    .geometry = {.width = 320, .height = 180, .fit = CUI_IMAGE_CONTAIN},
    .opacity = 1, .description = cui_string("Video surface")
};
if (decoded_frame)
    cui_video_surface(ui, id, &confirmed_view.timeline, &decoded_frame->frame, surface);
/* Decoded RGBA pixels stay live and immutable until draw-list consumption. */`,
 VideoPlayer:`/* Called inside the host's begin_frame/end_frame composition.
   Retain controls across frames. confirmed_view and confirmed_audio come from the host;
   decoded_frame is NULL while loading, otherwise matching source_id/generation.
   The host supplies a queue_video_request callback and video_host queue. */
static cui_video_controls_state controls = {0};
static cui_video_audio_state audio_controls = {0};
cui_video_player_options options = cui_video_player_defaults();
options.controls_options.on_request = queue_video_request;
options.controls_options.user = video_host;
cui_video_player_with_audio(ui, id, &theme, &controls, confirmed_view,
                            decoded_frame, options, &confirmed_audio, &audio_controls);
/* Queue copied typed requests without mutating controls/view during callbacks.
   After ALL draw-list rendering completes, apply supported host requests and
   acknowledge success in the next view. Volume changes preserve mute. Keep decoded RGBA8 pixels
   unchanged until rendering completes; increment bitmap.revision on edits.
   The host decodes/schedules frames and rejects stale source/generation requests. */`,
 'Root View':'cui_root_init(&root, plugins, 1, &registry, window);\ncui_root_bind_facilities(&root, dialogs, 2, &notifications);\n// On the trigger action, use caller-owned composed_dialog and layout storage.\ncui_root_dialog_open_composed_v1(&root, ui, &composed_dialog, trigger);\n// From the inspector trigger, mount a caller-owned Sheet descriptor.\ncui_root_sheet_open_composed_v2(&root, ui, &composed_sheet, sheet_trigger);\n// In Root application content, apply a switch requested by a Sheet action.\nif (switch_inspector)\n    cui_root_sheet_replace_composed_v2(&root, ui, &activity_sheet);\ncui_notification_advance advance = {0};\ncui_root_render_with_options(ui, id, &root, &theme, viewport, NULL, content, user, now,\n    (cui_root_render_options){.responsive_notifications = true, .notification_advance = &advance});\n// Schedule the next frame at advance.next_wake_seconds when nonzero.'
};
let wasm, catalog, documents, themes, selected, framePending=false, wakeTimer, lastTime=performance.now();
const reducedMotion=matchMedia('(prefers-reduced-motion: reduce)');
const systemDark=matchMedia('(prefers-color-scheme: dark)');
let themeChoice='system';
const lightDefault='default-light',darkDefault='default-dark';
function selectedPreset(){
 if(!themes)return null;
 const id=themeChoice==='system'?(systemDark.matches?darkDefault:lightDefault):themeChoice;
 return themes.findIndex(theme=>theme.id===id);
}
function effectiveTheme(){return themeChoice==='high-contrast'?2:themes?.[selectedPreset()]?.mode==='dark'?1:0;}
function paletteOption(id){return $('palette-menu').querySelector(`[data-palette="${id}"]`);}
function updatePaletteSelection(){
 const active=themeChoice==='system'?'system':themeChoice;
 for(const option of $('palette-menu').querySelectorAll('[role="option"]')){
  const chosen=option.dataset.palette===active;
  option.setAttribute('aria-selected',String(chosen));option.tabIndex=chosen?0:-1;
  if(chosen)option.querySelector('.palette-check').removeAttribute('hidden');
  else option.querySelector('.palette-check').setAttribute('hidden','');
 }
 $('palette-label').textContent=active==='system'?'Follow System':active==='high-contrast'?'High contrast':themes?.find(t=>t.id===active)?.name||'Follow System';
}
function syncTheme(){
 const preset=themes?.[selectedPreset()];
 // Keep the website identity for neutral/system presets; custom palettes still color the shell.
 const neutral=themeChoice==='system'||themeChoice==='high-contrast'||themeChoice===lightDefault||themeChoice===darkDefault;
 const colors=neutral?{}:preset?.colors||{};
 const tokens={'--bg':'background','--surface':'popover.background','--text':'foreground','--muted':'muted.foreground','--line':'border','--accent':'primary.background','--accent-foreground':'primary.foreground','--soft':'muted.background','--code':'muted.background'};
 for(const [css,key] of Object.entries(tokens)){
  if(colors[key])document.body.style.setProperty(css,colors[key]);
  else document.body.style.removeProperty(css);
 }
 const dark=themeChoice==='high-contrast'||preset?.mode==='dark';
 document.body.classList.toggle('system',themeChoice==='system');document.body.classList.toggle('dark',dark);document.body.classList.toggle('contrast',themeChoice==='high-contrast');
 document.body.style.colorScheme=dark?'dark':'light';
 $('theme').value=themeChoice==='system'?'3':themeChoice==='high-contrast'?'2':dark?'1':'0';
 updatePaletteSelection();requestFrame();
}
function chooseTheme(id){
 if(id!=='system'&&id!=='high-contrast'&&!themes.some(theme=>theme.id===id))return;
 themeChoice=id;try{localStorage.setItem('cui.theme',id);}catch{}syncTheme();closePalette(true);
}
function closePalette(restoreFocus=false){
 $('palette-menu').hidden=true;$('palette-trigger').setAttribute('aria-expanded','false');
 if(restoreFocus)$('palette-trigger').focus();
}
function openPalette(){
 $('palette-menu').hidden=false;$('palette-trigger').setAttribute('aria-expanded','true');
 (paletteOption(themeChoice)||paletteOption('system'))?.focus();
}
function buildPaletteMenu(){
 const menu=$('palette-menu');menu.replaceChildren();
 for(const [label,items] of [['System',[{id:'system',name:'Follow System'}]],['Light',themes.filter(t=>t.mode==='light')],['Dark',themes.filter(t=>t.mode==='dark')],['Accessibility',[{id:'high-contrast',name:'High contrast'}]]]){
  const group=document.createElement('div');group.setAttribute('role','group');group.setAttribute('aria-label',label);
  const heading=document.createElement('div');heading.className='palette-group-heading';heading.textContent=label;group.append(heading);
  for(const item of items){
   const option=document.createElement('button');option.type='button';option.setAttribute('role','option');option.dataset.palette=item.id;option.textContent=item.name;
   const check=document.createElementNS('http://www.w3.org/2000/svg','svg');check.setAttribute('viewBox','0 0 24 24');check.setAttribute('aria-hidden','true');check.classList.add('palette-check');
   const path=document.createElementNS('http://www.w3.org/2000/svg','path');path.setAttribute('d','m5 12 4 4L19 6');check.append(path);option.append(check);
   option.addEventListener('click',()=>chooseTheme(item.id));group.append(option);
  }menu.append(group);
 }
 updatePaletteSelection();
}
function stringAt(pointer,length){return decoder.decode(new Uint8Array(wasm.memory.buffer,pointer,length));}
function fatal(error){$('preview-note').textContent=`Browser preview unavailable: ${error.message}`; console.error(error);}
function wasiImports(){
 return {
  proc_exit:code=>{throw new Error(`CUI exited ${code}`)},
  fd_close:()=>8,fd_seek:()=>8,fd_fdstat_get:()=>8,fd_fdstat_set_flags:()=>8,
  fd_read:()=>8,fd_prestat_get:()=>8,fd_prestat_dir_name:()=>8,path_open:()=>8,
  fd_write:(fd,iovs,count,written)=>{const dv=new DataView(wasm.memory.buffer);let size=0;for(let i=0;i<count;i++){size+=dv.getUint32(iovs+i*8+4,true);}dv.setUint32(written,size,true);return 0;},
  environ_sizes_get:(count,bytes)=>{const dv=new DataView(wasm.memory.buffer);dv.setUint32(count,0,true);dv.setUint32(bytes,0,true);return 0;},
  environ_get:()=>0,
  clock_time_get:(clock,precision,ptr)=>{new DataView(wasm.memory.buffer).setBigUint64(ptr,BigInt(Math.round(performance.now()*1e6)),true);return 0;},
  random_get:(ptr,length)=>{crypto.getRandomValues(new Uint8Array(wasm.memory.buffer,ptr,length));return 0;}
 };
}
function requestFrame(){if(framePending||!wasm)return;framePending=true;requestAnimationFrame(()=>{framePending=false;try{render();}catch(e){fatal(e);}});}
function checkboxPreviewHeight(designScale){
 const density=Number($('density').value)?0.875:1;
 const fonts=[14,12,14,16,16,18,20,24,30,36,48,60,72,96,128];
 const indicators=[16,12,14,16,16,18,20,24,30,36,48,60,72,96,128];
 const font=fonts[designScale]*density,indicator=indicators[designScale]*density;
 const textWidth=Math.max(canvas.clientWidth-48-indicator-8*density,8*font);
 const labelLines=Math.ceil(15*font*.7/textWidth),detailLines=Math.ceil(38*font*.875*.7/textWidth);
 return Math.max(260,Math.ceil((labelLines+detailLines*.875)*font*1.5+indicator*.125+4*density+96));
}
function attachmentPreviewHeight(width,designScale){
 const density=Number($('density').value)?0.875:1;
 const fonts=[16,12,14,16,16,18,20,24,30,36,48,60,72,96,128];
 const controls=[64,20,24,32,32,40,48,56,64,80,104,128,152,200,264];
 const padding=[12,4,8,10,10,12,16,20,24,28,32,40,48,56,64];
 const gaps=[12,4,4,6,6,8,8,12,12,16,20,24,28,32,40];
 const font=fonts[designScale]*density,pad=padding[designScale]*density;
 const composed=$('attachment-composed').checked;
 const cardWidth=composed?Math.min(width-48,Math.max(320,18*font)):Math.max(260,16.25*font);
 const media=controls[designScale]*density;
 const metadata=1.25*(font+font*0.875)+2;
 const card=$('attachment-vertical').checked||(composed&&cardWidth<17*font)
  ?cardWidth-2*pad+metadata+gaps[designScale]*density+2*pad
  :Math.max(media,metadata);
 return Math.max(composed?160:420,Math.ceil(card+6+8+48));
}
function buttonPreviewHeight(width, controlHeight, scale){
 const columns=scale?(width<600?1:2):3;
 const rows=Math.ceil(12/columns)+3;
 const spacing=Number($('design-spacing').value);
 const gap=spacing<0?16:spacing*4;
 // Preview padding, primary control, counter label, variant rows, and their gaps.
 return Math.max(260,48+(rows+1)*controlHeight+26+(rows+1)*gap+16);
}
function descriptionPreviewHeight(width, scale, density){
 if(!scale)return 360;
 const fonts=[0,12,14,16,16,18,20,24,30,36,48,60,72,96,128];
 const heights=[0,20,24,32,32,40,48,56,64,80,104,128,152,200,264];
 const lines=[0,16,20,24,24,28,28,32,36,40,48,60,72,96,128];
 const paddings=[0,4,8,10,10,12,16,20,24,28,32,40,48,56,64];
 const font=fonts[scale]*density,labelFont=font*.875;
 const bordered=!$('description-plain').checked;
 const px=bordered?paddings[scale]*density:0;
 const py=bordered?(heights[scale]-lines[scale])*density/2:0;
 // Match the WASM preview's column and orientation decisions at the current font metrics.
 setCanvasFont(ctx,labelFont);
 const labelNeed=ctx.measureText('Created').width+2*px+4;
 setCanvasFont(ctx,font);
 const valueNeed=Math.max(ctx.measureText('October').width,ctx.measureText('Lovelace').width)+2*px;
 const contentWidth=Math.max(width,Math.max(labelNeed,valueNeed)+50)-48-(bordered?2:0);
 const horizontalCell=Math.max(2*labelNeed,Math.min(2*valueNeed,120+valueNeed));
 const vertical=$('description-vertical').checked||labelNeed>120||horizontalCell>contentWidth;
 const minCell=vertical?Math.max(labelNeed,valueNeed):horizontalCell;
 const columns=Math.max(1,Math.min(Number($('description-columns').value),Math.floor(contentWidth/minCell)));
 // Each row in this example has at most two entries and shares unused columns.
 const cell=contentWidth/Math.min(columns,2);
 const labelWidth=vertical?cell:Math.min(120,cell/2);
 const lineCount=(value,size,space)=>{
  setCanvasFont(ctx,size);
  let lines=1,run='';
  for(const word of value.split(' ')){
   const next=run?`${run} ${word}`:word;
   if(run&&ctx.measureText(next).width>space){lines++;run=word}else run=next;
  }
  return lines;
 };
 const item=(label,value)=>{
  const labelSpace=Math.max(1,labelWidth-2*px-2);
  const valueSpace=Math.max(1,(vertical?cell:cell-labelWidth)-2*px);
  const labelHeight=lineCount(label,labelFont,labelSpace)*labelFont*1.618;
  const valueHeight=lineCount(value,font,valueSpace)*font*1.618;
  return (vertical?labelHeight+valueHeight:Math.max(labelHeight,valueHeight))+4*py+2;
 };
 const entries=[['Owner','Ada Lovelace'],['Team','Core UI'],['Status','In progress'],['Created','12 October 2026']];
 const row=(a,b)=>columns===1?item(...entries[a])+item(...entries[b]):Math.max(item(...entries[a]),item(...entries[b]));
 return Math.max(360,48+row(0,1)+8+row(2,3)+32);
}
function settingsPreviewHeight(scale,density){
 if(!scale)return 640;
 const fonts=[0,12,14,16,16,18,20,24,30,36,48,60,72,96,128];
 const heights=[0,20,24,32,32,40,48,56,64,80,104,128,152,200,264];
 const gaps=[0,4,4,6,6,8,8,12,12,16,20,24,28,32,40];
 const font=fonts[scale]*density;
 // Search, two page entries, selected header, group heading, first setting and scroll room.
 return Math.max(640,48+2*heights[scale]*density+12*font+8*gaps[scale]*density);
}
// The decoder is a host service, never an HTML control overlay. Its bounded
// staging copy is completed before CUI composition and Canvas consumption.
const videoHost=(()=>{
 const CAP_MUTE=1,CAP_VOLUME=2,REQUEST_MUTE=5,REQUEST_VOLUME=6;
 let active=null,serial=0,decodedFrames=0;
 const snapshot=()=>active?{active:true,decodedFrames,session:active.session,generation:active.generation,
  time:active.media.currentTime,duration:active.media.duration,paused:active.media.paused,
  rate:active.media.playbackRate,frames:active.frames,checksum:active.checksum,
  requests:active.requests.slice(),error:active.error,source:active.media.currentSrc,asset:active.asset,
  seeking:active.media.seeking,muted:active.media.muted,volume:active.media.volume,audioDecodedBytes:active.media.webkitAudioDecodedByteCount??null,loop:active.media.loop}: {active:false,decodedFrames};
 const valid=s=>active===s;
 function status(s,message='',failed=false){
  if(!valid(s))return;
  if(message){s.error=message;s.failed=failed;}
  $('video-host-status').textContent=s.error||(s.mode==='Video'?'Bare video surface; the browser host automatically plays this muted sample.':'VideoPlayer with sound; play to hear the quiet sample tone. Skip ±2 seconds, rate 1× / 1.5×.');
 }
 function sync(){
  const s=active;if(!s)return;
  const m=s.media,duration=Number.isFinite(m.duration)?m.duration:0;
  if(!m.seeking&&!s.scrubbing&&!m.paused&&m.currentTime+.5<s.lastTime){s.generation++;s.ticket++;cancelFrame(s);}
  s.lastTime=m.currentTime;
  const ready=m.readyState>=2;
  const state=s.failed?3:!duration?1:m.seeking&&!s.scrubbing?2:ready?0:2;
  wasm.gallery_video_sync(s.session,s.generation,Math.max(0,m.currentTime),duration,m.playbackRate,
   Number(!m.paused&&!m.ended),state,1|8|(m.seekable.length&&m.seekable.end(m.seekable.length-1)>0?2:0)|(document.fullscreenEnabled?4:0),Number(document.fullscreenElement===$('video-player-stage')),
   s.audioCaps,Number(m.muted),m.volume);
 }
 function cancelFrame(s){
  if(s.frameCallback!==null){if(s.media.cancelVideoFrameCallback)s.media.cancelVideoFrameCallback(s.frameCallback);else cancelAnimationFrame(s.frameCallback);s.frameCallback=null;}
 }
 function capture(s,ticket=s.ticket){
  if(!valid(s)||ticket!==s.ticket||s.media.seeking||s.media.readyState<2)return;
  if(s.media.videoWidth!==320||s.media.videoHeight!==180){status(s,'Sample dimensions must be 320 × 180.',true);requestFrame();return;}
  try{
   sync();s.context.drawImage(s.media,0,0,320,180);
   const bytes=s.context.getImageData(0,0,320,180).data;
   const pointer=wasm.gallery_video_buffer(s.session,s.generation);
   if(!pointer||!valid(s)||ticket!==s.ticket)return;
   new Uint8Array(wasm.memory.buffer,pointer,bytes.length).set(bytes);
   if(wasm.gallery_video_commit(s.session,s.generation,s.media.currentTime)){
    s.frames++;decodedFrames++;let hash=2166136261;for(let i=0;i<bytes.length;i+=97)hash=Math.imul(hash^bytes[i],16777619);s.checksum=hash>>>0;requestFrame();
   }
  }catch(error){status(s,`Frame transfer failed: ${error.message}`,true);requestFrame();}
 }
 function schedule(s){
  if(!valid(s)||s.media.paused||s.frameCallback!==null||s.media.seeking)return;
  const ticket=s.ticket;
  const frame=()=>{s.frameCallback=null;if(!valid(s)||ticket!==s.ticket)return;capture(s,ticket);schedule(s);};
  s.frameCallback=s.media.requestVideoFrameCallback?s.media.requestVideoFrameCallback(frame):requestAnimationFrame(frame);
 }
 function seek(s,time,terminal){
  cancelFrame(s);s.ticket++;
  if(terminal){s.generation++;s.scrubbing=false;}
  s.media.currentTime=Math.max(0,Math.min(s.media.duration,time));sync();
 }
 function stop(){
  const s=active;if(!s)return;active=null;cancelFrame(s);
  for(const [event,fn] of s.listeners)s.media.removeEventListener(event,fn);
  if(document.fullscreenElement===$('video-player-stage'))void document.exitFullscreen().catch(()=>{});
  s.abort.abort();s.media.pause();s.media.removeAttribute('src');s.media.load();
  if(s.url)URL.revokeObjectURL(s.url);
  wasm.gallery_video_session(0);$('video-host-status').hidden=true;
 }
 function start(mode){
  if(active?.mode===mode)return;
  if(active)stop();
  const media=document.createElement('video'),decoder=document.createElement('canvas');
  decoder.width=320;decoder.height=180;media.muted=mode==='Video';media.loop=true;media.playsInline=true;media.preload='auto';
  let audioCaps=0;
  if(mode==='VideoPlayer'){
   media.muted=true;
   if(media.muted)audioCaps|=CAP_MUTE;
   media.muted=false;
   const initialVolume=media.volume;
   try{
    media.volume=.5;
    if(media.volume===.5){
     media.volume=initialVolume;
     if(media.volume===initialVolume)audioCaps|=CAP_VOLUME;
    }
   }catch(_error){/* Some media hosts expose a read-only volume. */}
  }
  const s={mode,media,decoder,context:decoder.getContext('2d',{willReadFrequently:true}),session:++serial,
   generation:1,ticket:1,frames:0,checksum:0,frameCallback:null,listeners:[],requests:[],error:'',failed:false,scrubbing:false,seekOrigin:0,lastTime:0,operation:0,abort:new AbortController(),url:null,asset:'',audioCaps};
  active=s;wasm.gallery_video_session(s.session);$('video-host-status').hidden=false;status(s);
  const on=(event,fn)=>{s.listeners.push([event,fn]);media.addEventListener(event,fn);};
  for(const event of ['loadedmetadata','loadeddata','canplay','timeupdate','ratechange','volumechange','waiting','playing','pause','ended'])on(event,()=>{
   if(!valid(s))return;if(event==='pause'||event==='ended')cancelFrame(s);
   sync();if(event==='loadeddata'){capture(s);if(mode==='Video')void media.play().catch(error=>{if(valid(s))status(s,`Autoplay rejected: ${error.message}`);});}schedule(s);requestFrame();
  });
  on('seeked',()=>{if(valid(s)){capture(s);schedule(s);requestFrame();}});
  const sources=[['video/webm; codecs="vp8"','./assets/video/sample.webm'],['video/mp4','./assets/video/sample.mp4']];
  const available=sources.filter(([type])=>media.canPlayType(type));let source=0;
  async function loadSource(){
   const candidate=available[source];
   if(!candidate){status(s,'This browser advertises neither VP8 WebM nor H.264 MP4 decoding.',true);sync();requestFrame();return;}
   try{
    // Fully buffered small fixture: Pages need not support byte ranges. Never
    // accept an unbounded body, even when Content-Length is absent or untrusted.
    const response=await fetch(candidate[1],{signal:s.abort.signal});
    if(!response.ok||!response.body)throw Error(`Sample fetch failed (${response.status})`);
    const limit=512*1024,reader=response.body.getReader(),chunks=[];let size=0;
    try{for(;;){const {done,value}=await reader.read();if(done)break;
     size+=value.byteLength;if(size>limit)throw Error('Encoded sample exceeds 512 KiB limit');chunks.push(value);
    }}catch(error){await reader.cancel();throw error;}finally{reader.releaseLock();}
    if(!valid(s))return;
    if(s.url)URL.revokeObjectURL(s.url);
    s.url=URL.createObjectURL(new Blob(chunks,{type:candidate[0].split(';')[0]}));
    s.asset=candidate[1];media.src=s.url;media.load();
   }catch(error){if(valid(s)&&error.name!=='AbortError'){status(s,error.message,true);sync();requestFrame();}}
  }
  on('error',()=>{if(!valid(s))return;
   if(source+1<available.length){source++;s.ticket++;s.generation++;cancelFrame(s);s.error='';void loadSource();}
   else{status(s,`Sample cannot be decoded (media error ${media.error?.code||'unknown'}).`,true);sync();requestFrame();}
  });
  void loadSource();
  sync();
 }
 function drain(){
  const s=active;if(!s)return;
  const requests=Array.from({length:wasm.gallery_video_request_count()},(_,i)=>Array.from({length:5},(_,f)=>wasm.gallery_video_request(i,f)));
  const overflow=wasm.gallery_video_overflow();
  wasm.gallery_video_drain(); // Never reenter CUI from a request callback.
  if(overflow){
   if(s.scrubbing)seek(s,s.seekOrigin,true);
   else{s.generation++;s.ticket++;cancelFrame(s);}
   status(s,'Video request limit: batch exceeds 32 requests; entire batch rejected.');sync();requestFrame();return;
  }
  const generation=s.generation;
  for(const [kind,phase,source,epoch,value] of requests){
   if(!valid(s)||source!==s.session||epoch!==generation)continue;
   s.requests.push({kind,phase,value});if(s.requests.length>32)s.requests.shift();s.error='';status(s);
   const operation=kind<REQUEST_MUTE?++s.operation:s.operation,ticket=s.ticket;
   const current=()=>valid(s)&&operation===s.operation&&ticket===s.ticket;
   try{
    if(kind===0){if(value){s.media.play().catch(error=>{if(current()){status(s,`Play rejected: ${error.message}`);sync();requestFrame();}});}else s.media.pause();}
    else if(kind===1){if(phase===0){s.seekOrigin=s.media.currentTime;s.scrubbing=true;}else seek(s,phase===3?s.seekOrigin:value,phase===2||phase===3);}
    else if(kind===2)seek(s,s.media.currentTime+value,true);
    else if(kind===3){const operation=value?$('video-player-stage').requestFullscreen?.():document.exitFullscreen?.();if(!operation)status(s,'Fullscreen is unavailable.');else operation.catch(error=>{if(current()){status(s,`Fullscreen rejected: ${error.message}`);requestFrame();}});}
    else if(kind===4)s.media.playbackRate=value;
    else if(kind===REQUEST_MUTE && (s.audioCaps&CAP_MUTE))s.media.muted=value!==0;
    else if(kind===REQUEST_VOLUME && (s.audioCaps&CAP_VOLUME))s.media.volume=value;
   }catch(error){status(s,`Media request rejected: ${error.message}`);}
  }
  sync();if(requests.length)requestFrame();
 }
 document.addEventListener('fullscreenchange',()=>{if(active){sync();requestFrame();}});
 window.addEventListener('keydown',event=>{
  if(event.key==='Escape'&&document.fullscreenElement===$('video-player-stage')){
   event.preventDefault();event.stopPropagation();
   void document.exitFullscreen().catch(error=>{if(active)status(active,`Fullscreen exit rejected: ${error.message}`);});
  }
 },true);
 return {start,stop,sync,drain,snapshot};
})();

function orderedTimeField(){
 return selected?.name==='TimeField'&&$('time-field-tab-mode').value==='ordered';
}
function render(){
 clearTimeout(wakeTimer);
 if(!selected || (!selected.example && !(selected.name in stories)))return;
 if(selected.name==='Input Group')$('design-size').hidden=$('group-mode').value==='5';
 const designScale=($('design-size').hidden?0:Number($('design-size').value)),designHeights=[0,20,24,32,32,40,48,56,64,80,104,128,152,200,264];
 const gaps=[0,4,4,6,6,8,8,12,12,16,20,24,28,32,40];
 const accordion=selected.name==='Accordion',disclosure=accordion||selected.name==='Collapsible';
 const disclosureMode=Number($('disclosure-mode').value);
 const styledDisclosureHeadings=disclosureMode===5||disclosureMode===6;
 const largeDisclosureHeadings=disclosure&&styledDisclosureHeadings&&designScale>=8;
 const timeField=selected.name==='TimeField';
 const choiceDialog=['Select','Combobox'].includes(selected.name)&&$('combobox-dialog').checked;
 const orderedTime=orderedTimeField();
 const timeFieldHeight=designHeights[designScale]*($('density').value==='1'?.875:1);
 const wideTimeField=timeField&&designScale>=8;
 const pagination=selected.name==='Pagination';
 const paginationMode=Number($('pagination-mode').value);
 const paginationNumbered=paginationMode===1||paginationMode===3;
 const paginationFrench=$('pagination-language').value==='fr';
 const paginationPages=Number($('pagination-visible-pages').value);
 const paginationCustom=pagination&&$('pagination-custom').checked?paginationCustomHeight():0;
 $('pagination-height-control').hidden=!paginationCustom;
 $('pagination-height').disabled=!paginationCustom;
 $('design-size').disabled=Boolean(paginationCustom);
 const paginationHeight=paginationCustom||designHeights[designScale];
 const paginationWidthFactor=paginationMode===2?1:paginationFrench||paginationMode===3?4:3;
 const paginationItemWidth=paginationWidthFactor*paginationHeight;
 const paginationMinWidth=paginationItemWidth+48;
 const avatarDiameter=selected.name==='Avatar'?wasm.gallery_avatar_metric(designScale,Number($('avatar-rem').value),0):0;
 const theme=effectiveTheme(),density=Number($('density').value),otpGroups=Number($('otp-groups').value);
 wasm.gallery_theme_preset(themeChoice==='high-contrast'?-1:selectedPreset());
 const sizedField=selected.name==='NumberInput'||selected.name==='OtpInput';
 const fieldWidth=sizedField?wasm.gallery_field_width(stories[selected.name],theme,density,designScale,otpGroups):0;
 const canvasWrap=canvas.parentElement;
 canvasWrap.style.overflowX=selected.name==='Avatar'||wideTimeField||pagination||largeDisclosureHeadings||fieldWidth>0?'auto':'';
 canvas.style.minWidth=selected.name==='Avatar'?`${avatarDiameter+48}px`:wideTimeField?`${Math.ceil(4*timeFieldHeight)+48}px`:pagination?`${paginationMinWidth}px`:largeDisclosureHeadings?`${4*designHeights[designScale]+48}px`:fieldWidth>0?`${Math.ceil(fieldWidth)+48}px`:'0';
 const widePagination=pagination&&canvasWrap.scrollWidth>canvasWrap.clientWidth;
 const wideDisclosure=largeDisclosureHeadings&&canvasWrap.scrollWidth>canvasWrap.clientWidth;
 const wideField=fieldWidth>0&&canvasWrap.scrollWidth>canvasWrap.clientWidth;
 canvas.style.touchAction=wideTimeField||widePagination||wideDisclosure||wideField?'pan-x':'none';
 const width=canvas.clientWidth;let height=selected.name==='Slider'?($('slider-axis').value==='1'?420:300):timeField?Math.max(width<420?560:360,timeFieldHeight+240):choiceDialog?440:selected.name==='Dialog'?480:selected.name==='AlertDialog'?320:selected.name==='Popover'?($('popover-mode').value!=='0'?520:320):selected.name==='Avatar'?avatarDiameter+390:['Video','VideoPlayer'].includes(selected.name)?(document.fullscreenElement===$('video-player-stage')?innerHeight:Math.min(640,Math.max(160,width-48))*180/320+(selected.name==='VideoPlayer'?(width-48<268?240:width-48<488?200:144):48)):selected.example?840:selected.name==='Button'?buttonPreviewHeight(width,designScale?designHeights[designScale]*($('density').value==='1'?.875:1):40,designScale):selected.name==='Checkbox'?checkboxPreviewHeight(designScale):['Alert','Bubble'].includes(selected.name)?(noticeLargeType.checked?760:540):selected.name==='Empty'?(noticeLargeType.checked?500:320):selected.name==='Toolbar'?460:selected.name==='Badge'?400:selected.name==='Editor'?560:selected.name==='Plot'?(plotViewportActive()?440:$('plot-mode').value==='8'?332:288):selected.name==='Dock'?520:selected.name==='VirtualList'?($('virtual-axis').value==='2'?390:360):selected.name==='Message'?500:selected.name==='MessageScroller'?550:selected.name==='Sidebar'?500:selected.name==='Textarea'?360:selected.name==='Carousel'?420:selected.name==='Command'?480:selected.name==='Root View'?520:selected.name==='TextView'?640:selected.name==='Chart'?440:selected.name==='Speech'?400:selected.name==='Questionnaire'?560:selected.name==='Settings'?settingsPreviewHeight(designScale,($('density').value==='1'?.875:1)):selected.name==='Image'?320:selected.name==='Attachment'?attachmentPreviewHeight(width,designScale):selected.name==='DescriptionList'?descriptionPreviewHeight(width,designScale,($('density').value==='1'?.875:1)):selected.name==='Resizable'?($('resizable-nested').checked?440:360):selected.name==='Theme'?1150:selected.name==='Accordion'?650:selected.name==='Collapsible'?380:selected.name==='Notification'?720:selected.name==='Form'?Math.max(formLargeType.checked?440:360,designScale>0?designHeights[designScale]*6+180:360):selected.name==='Stepper'?Math.max(520,$('stepper-mode').value!=='0'?10*designHeights[Number($('stepper-design').value)]+240:520):selected.name==='Calendar'?560:selected.name==='DatePicker'?(wasm.gallery_control_stats(9)?Math.min(680,Math.max(300,innerHeight-180)):Math.min(520,Math.max(220,innerHeight-180))):selected.name==='ColorPicker'?(850+Math.max(0,designHeights[designScale]-designHeights[3])):selected.name==='DataTable'?420:selected.name==='Tree'?(width<300?504:464):selected.name==='Table'?Math.max(320,designScale>0?5*designHeights[designScale]*($('density').value==='1'?.875:1)+112:320):['Menu','ContextMenu'].includes(selected.name)?420:260;const dpr=Math.min(devicePixelRatio||1,3);
 if(sizedField)height=Math.max(height,designHeights[designScale]+(selected.name==='OtpInput'?180:100));
 if(selected.name==='DatePicker'&&designScale>=8)
  height=Math.max(height,2*designHeights[designScale]+440);
 if(selected.name==='Badge'&&badgeLayout.value==='0')
  height=width-48<220?430:340;
 if(selected.name==='Badge'&&badgeLayout.value==='2')
  height=Math.max(260,48+2*designHeights[designScale]);
 if(selected.name==='Label')
  height=width>=320?416:width>=188?536:580;
 if(selected.name==='Skeleton'&&skeletonLayout.value!=='0')
  height=Math.max(height,48+14*Number(skeletonRem.value));
 if(selected.name==='Tabs'&&$('tabs-mode').value==='2')
  height=Math.max(height,340);
 if(disclosure){
  const rows=accordion?(disclosureMode===3?5:3):1;
  const multiple=$('disclosure-multiple').checked;
  const panelRoom=multiple&&(disclosureMode===1||disclosureMode===2||styledDisclosureHeadings)?440:210;
  const wrappedRoom=styledDisclosureHeadings?(largeDisclosureHeadings?5:2)*designHeights[designScale]+120:0;
  height=Math.max(height,rows*(designHeights[designScale]+gaps[designScale])+panelRoom+wrappedRoom);
 }
 if(selected.name==='Carousel'){
  const innerWidth=Math.max(1,width-144),named=designHeights[designScale];
  const arrow=Math.min(innerWidth,named||32),marker=Math.min(innerWidth,named||20);
  const arrowHeight=innerWidth>=2*arrow+8?arrow:2*arrow+8;
  const columns=Math.max(1,Math.floor((innerWidth+4)/(marker+4)));
  const markerRows=Math.ceil(4/columns);
  height=Math.max(height,360+arrowHeight+markerRows*marker+(markerRows-1)*4);
 }
 if(orderedTime)height=Math.max(360,2*timeFieldHeight+224);
 if(selected.name==='Sheet'&&sheetLargeType.checked)height=440;
 if(pagination){
  const controlHeight=paginationHeight,gap=paginationCustom?6*paginationCustom/32:gaps[designScale];
  const items=paginationNumbered?paginationPages+(paginationMode===3?4:6):paginationMode===2?2:5;
  const perRow=Math.max(1,Math.floor((width-48+gap)/(paginationItemWidth+gap)));
  height=Math.max(height,Math.ceil(items/perRow)*(controlHeight+gap)+100);
  $('pagination-visible-pages').hidden=!paginationNumbered;
  wasm.gallery_pagination_options(paginationMode,paginationPages,paginationFrench,paginationCustom);
 }
 if(selected.name==='Rating'){
  height=Math.max(height,designHeights[designScale]*2+70);
  wasm.gallery_rating_options($('rating-shape').value==='1',$('rating-half').checked,$('rating-preview').checked);
 }
 if(designScale>=7&&['DropdownButton','Badge','Tag','Attachment','Progress','Settings','Tabs','DescriptionList','Icon','Toolbar','Questionnaire','Speech'].includes(selected.name))height=Math.max(height,designHeights[designScale]*(selected.name==='Questionnaire'?8:4)+140);
 const typographyPreview=selected.name==='Theme';
 if(!typographyPreview)canvas.style.height=`${height}px`;
 ctx.setTransform(dpr,0,0,dpr,0,0);
 wasm.gallery_scrollbar_options(Number($('scrollbar-policy').value),Number($('scrollbar-width').value),Number($('scrollbar-radius').value),Number($('scrollbar-track').checked));
 const indexedTable=selected.name==='DataTable'&&$('table-mode').value==='7';
 wasm.gallery_table_mode(Number($('table-mode').value));
 if(!indexedTable)wasm.gallery_table_pin(Number($('table-pin').value));
 if(selected.name==='DataTable'){
  $('table-pin').hidden=indexedTable;
  $('table-selection').hidden=indexedTable;
 }
 wasm.gallery_table_selection_mode(Number($('table-selection').value));
 wasm.gallery_table_appearance($('table-custom-header').checked,$('table-striped').checked,$('table-merged-cells').checked,$('table-cell-styles').checked);
 const sheetEdge=Number($('surface-variant').value),sheetStyle=Number(sheetAppearance.value);
 const sheetInset=sheetPlacement.value==='1';
 const inputMode=Number(sheetInput.value),customSheetHeader=sheetHeader.value==='1';
 wasm.gallery_surface_variant(sheetEdge,sheetStyle,Number(sheetInset),inputMode,Number(customSheetHeader),Number(sheetLargeType.checked));
 if(selected.name==='Sheet')$('snippet').textContent=sheetUsage(sheetEdge,sheetStyle,sheetInset,inputMode,customSheetHeader,sheetLargeType.checked);
 const backdrop=Number(dialogBackdrop.value);
 wasm.gallery_dialog_options(Number(dialogLongBody.checked),backdrop,Number(dialogLargeType.checked));
 if(!dialogBackdrop.hidden)$('snippet').textContent=dialogUsage(selected.name==='AlertDialog',backdrop,dialogLargeType.checked);
 wasm.gallery_popover_options(...popoverValues());
 for(const input of popoverControls.querySelectorAll('select,input'))
  if(input.id!=='popover-mode')input.disabled=$('popover-mode').value==='2'||($('popover-mode').value==='0'&&!['popover-trigger','popover-appearance','popover-dismissal'].includes(input.id));
 wasm.gallery_button_collection(Number($('button-collection').value));
 wasm.gallery_button_focus(Number(buttonFocusControl.value));
 wasm.gallery_input_mode(Number($('input-mode').value));
 wasm.gallery_disclosure_options(disclosureMode,Number($('disclosure-multiple').checked));
 wasm.gallery_image_options(Number($('image-state').value),Number($('image-fit').value),Number($('image-grayscale').checked),Number($('image-opacity').checked));
 const attachmentComposed=$('attachment-composed').checked;
 $('attachment-status').hidden=selected.name!=='Attachment'||attachmentComposed;
 wasm.gallery_attachment_options(Number($('attachment-status').value),Number($('attachment-vertical').checked),Number(attachmentComposed));
 wasm.gallery_description_options(Number($('description-columns').value),Number($('description-vertical').checked),Number($('description-plain').checked),Number($('description-size').value));
 wasm.gallery_status_options(Number($('status-right').checked),Number($('status-custom').checked));
 wasm.gallery_chrome_typography(Number($('chrome-typography').checked));
 wasm.gallery_dock_title_mode(Number($('dock-title-mode').checked));
 $('resizable-vertical-control').hidden=selected.name!=='Resizable'||$('resizable-nested').checked;
 wasm.gallery_resizable_nested_options(Number($('resizable-nested').checked));
 wasm.gallery_stepper_options(...stepperValues(),Number(stepperType.value));
 wasm.gallery_resizable_options(Number($('resizable-vertical').checked),Number($('resizable-disabled').checked));
 wasm.gallery_icon_options(Number($('icon-choice').value),Number($('icon-size').value),Number($('icon-rotate').checked),Number($('icon-color').checked),Number(iconLayoutControl.value));
 wasm.gallery_toolbar_options(Number($('toolbar-size').value),Number($('toolbar-grouped').checked),Number($('toolbar-input').checked),Number($('toolbar-serif').checked));
 const settingsWorkspaces=$('settings-example').value==='1';
 $('settings-reveal-workspace').hidden=selected.name!=='Settings'||!settingsWorkspaces;
 wasm.gallery_settings_options(Number($('settings-size').value),Number($('settings-variant').value),
  Number(settingsWorkspaces),Number(settingsRevealWorkspace));
 settingsRevealWorkspace=false;
 const carouselVisible=Number($('carousel-visible').value);
 const carouselVertical=$('carousel-axis').value==='1',carouselLooping=$('carousel-loop').checked;
 wasm.gallery_carousel_options(Number(carouselVertical),Number(carouselLooping),carouselVisible);
 wasm.gallery_command_palette_options(Number($('command-modal').checked),Number($('command-loading').checked),Number($('command-filterable').checked),Number($('command-details').checked),Number($('command-large-text').checked),Number($('command-surface-style').checked));
 wasm.gallery_text_view_motion(Number($('motion-duration').value),Number($('motion-stagger').value),Number($('motion-easing').value));
 const readingTypography=$('text-view-reading-type').checked;
 const readingCodeFamily=shapedFonts?3:loadedBundledTextFamilies.has(5)?5:0;
 wasm.gallery_text_view_options(Number($('text-view-format').value),Number($('text-view-scroll').checked),
  Number($('text-view-fade').checked),Number(readingTypography),readingTypography?readingCodeFamily:0);
 const chartKind=Number($('chart-kind').value), chartHasDots=chartKind===0||chartKind===4;
 const chartHasLegend=chartKind===0||chartKind===1||chartKind===4;
 const chartShowsLegend=chartHasLegend&&$('chart-series-legend').checked;
 $('chart-series-legend-control').hidden=selected.name!=='Chart'||!chartHasLegend;
 $('chart-dots-control').hidden=selected.name!=='Chart'||!chartHasDots;
 $('chart-value-axis-control').hidden=selected.name!=='Chart'||chartKind>2;
 $('chart-large-axis-control').hidden=selected.name!=='Chart'||(chartKind===3&&!$('chart-labels').checked);
 $('chart-label-mode').textContent=chartKind===0||chartKind===1?'Long category labels':chartKind===2?'Bar values':'Labels';
 wasm.gallery_chart_options(chartKind,Number($('chart-curve').value),Number(chartHasDots&&$('chart-dots').checked),
  Number($('chart-labels').checked),Number($('chart-animate').checked),Number($('chart-value-axis').checked),
  Number(chartShowsLegend),Number($('chart-large-axis').checked));
 if(selected.name==='Chart'){
  const snippet=$('snippet'),usage=chartShowsLegend?chartLegendExample:snippets.Chart;
  if(snippet.textContent!==usage)snippet.textContent=usage;
 }
 wasm.gallery_chart_content(Number($('chart-custom-rows').checked));
 wasm.gallery_chart_appearance(Number($('chart-tooltip-appearance').value));
 wasm.gallery_speech_options(Number($('speech-size').value),Number($('speech-unavailable').checked));
 wasm.gallery_questionnaire_options(Number($('questionnaire-size').value),$('questionnaire-shortcuts').checked?Number($('questionnaire-numbers').checked):-1,Number($('questionnaire-custom').checked));
 wasm.gallery_questionnaire_progress_mode(Number($('questionnaire-progress').value));
 wasm.gallery_questionnaire_presentation_mode(Number(questionnairePresentationControl.value));
 wasm.gallery_sidebar_options(Number($('sidebar-mode').value),Number($('sidebar-side').value),Number($('sidebar-collapsed').checked),Number($('sidebar-large-text').checked));
 wasm.gallery_textarea_options(Number($('textarea-rows').value),Number($('textarea-grow').checked),Number($('textarea-readonly').checked),Number($('textarea-nowrap').checked),Number(textareaLayout.value));
 wasm.gallery_title_options(Number($('title-decoration').value),Number($('title-close').checked),Number($('title-fullscreen').checked));
 const typographyPaint=Number(textPaintControl.value);
 const paragraphTypography=typographyPaint===1||typographyPaint>=3;
 textAlignmentControl.hidden=textWrapControl.hidden=!typographyPreview||!paragraphTypography;
 textLineHeightControl.hidden=!typographyPreview||typographyPaint===2;
 textTrackingControl.hidden=!shapedFonts||(!typographyPreview&&selected.name!=='TextView');
 wasm.gallery_typography_tracking?.(Number(textTrackingControl.value));
 wasm.gallery_typography_options(Number($('text-family').value),Number($('text-size').value),
  Number($('text-weight').value),Number($('text-italic').checked),typographyPaint,Number(textAlignmentControl.value),
  textLineHeightControl.hidden?0:Number(textLineHeightControl.value),Number(textWrapControl.value));
 typographyUsage();
 wasm.gallery_effects_options(Number($('effect-angle').value),Number($('effect-opacity').value),Number($('effect-blur').value));
 wasm.gallery_plot_mode(Number($('plot-mode').value),Number($('plot-pan-axes').value),Number($('plot-large-axis').checked));
 wasm.gallery_virtual_mode(Number($('virtual-axis').value));
 if(selected.name==='Icon')$('design-size').hidden=iconLayoutControl.value==='4';
 wasm.gallery_design_options(($('design-size').hidden?0:Number($('design-size').value)),Number($('design-radius').value),Number($('design-spacing').value));
 wasm.gallery_slider_options(...sliderValues());
 wasm.gallery_control_cursor(Number(controlCursor.value));
 wasm.gallery_control_options(Number($('control-size').value),Number($('choice-required').checked),Number($('choice-invalid').checked),Number($('choice-skip-tab').checked),Number($('switch-side').checked),Number($('switch-color').checked),Number($('toggle-variant').value),Number($('toggle-segmented').checked),Number($('toggle-selection').value),Number(controlShadowsEnabled()),Number($('radio-tab-order').checked),Number($('radio-styled-cards').checked),Number($('radio-mode').value),Number($('radio-accept').checked));
 wasm.gallery_avatar_options(Number($('avatar-source').value),Number($('avatar-palette').checked),Number($('avatar-hue').value),Number($('avatar-placeholder').value),Number($('avatar-rem').value));
 if(selected.name==='Badge'){
  wasm.gallery_badge_options(Number(badgeLayout.value));
  if(badgeLayout.value==='2')$('snippet').textContent=badgeLabelUsage(designScale);
 }
 wasm.gallery_message_options(Number($('message-alignment').value),Number($('message-variant').value),Number($('message-inset').value),Number($('message-avatar').checked),Number($('message-scrollbar').checked),Number($('message-large-type').checked));
 $('dropdown-shadow').disabled=$('dropdown-paint').value==='0'||$('dropdown-variant').value!=='11';
 wasm.gallery_dropdown_metadata_options(...['names','order','skip','toggle'].map(k=>Number($('dropdown-'+k).value)));
 wasm.gallery_dropdown_style_options(Number($('dropdown-paint').value),Number($('dropdown-shadow').checked));
 wasm.gallery_dropdown_options(...['variant','size','halves','action','anchor'].map(k=>Number($('dropdown-'+k).value)),Number($('dropdown-outline').checked),Number($('dropdown-selected').checked));
 wasm.gallery_tabs_options(Number($('tabs-mode').value),Number($('tabs-size').value),Number($('tabs-variant').value),Number($('tabs-manual').checked),Number($('tabs-reorder').checked),Number($('tabs-typography').checked));
 wasm.gallery_progress_mode(Number($('progress-mode').value));
 const progressShape=Number($('progress-shape').value);
 wasm.gallery_progress_shape(progressShape);
 progressBackgroundLabel.hidden=selected.name!=='Progress'||progressShape!==0||
   typeof OffscreenCanvas!=='function';
 if(selected.name==='Skeleton'){
  wasm.gallery_skeleton_options(Number(skeletonState.value),Number(skeletonAppearance.value),
                                Number(skeletonLayout.value),Number(skeletonRem.value));
 }
 wasm.gallery_spinner_contract_options(Number($('spinner-sizing').value),Number($('spinner-rem').value));
 wasm.gallery_tooltip_preview(Number($('tooltip-preview').value));
 wasm.gallery_hover_policy(Number($('hover-policy').value));
 wasm.gallery_hover_preview(Number($('hover-preview').value),Number($('hover-appearance').value),Number($('hover-anchor').value));
 wasm.gallery_spinner_options(Number($('spinner-size').value),Number($('spinner-icon').value),Number($('spinner-color').value),Number($('spinner-easing').value));
 wasm.gallery_shimmer_mode(Number($('shimmer-mode').value));
 wasm.gallery_notification_options(Number($('notification-anchor').value),Number($('notification-kind').value),Number($('notification-autohide').checked),Number($('notification-typography').checked));
 wasm.gallery_tag_options(Number($('tag-variant').value),Number($('tag-color').value),Number($('tag-outline').checked),Number($('tag-pill').checked));
 wasm.gallery_marker_options(Number($('marker-variant').value),Number($('marker-loading').value),Number($('marker-alignment').value),Number($('marker-icon').checked));
 wasm.gallery_otp_options(otpGroups,Number($('otp-mask').checked));
 wasm.gallery_group_mode(Number($('group-mode').value));
 wasm.gallery_form_mode(Number($('form-mode').value));
 wasm.gallery_notice_typography(Number(noticeLargeType.checked));
 if(!noticeTypeControl.hidden){
  const content=snippets[selected.name];
  $('snippet').textContent=noticeLargeType.checked?`cui_begin_box(ui, 0, (cui_box){.width = 360});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
              CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
    .font_size = 24, .line_height = 32});
${content}
cui_end_box(ui);`:content;
 }
 wasm.gallery_form_typography(Number(formLargeType.checked));
 if(selected.name==='Form')$('snippet').textContent=formLargeType.checked?responsiveFormUsage:snippets.Form;
 wasm.gallery_date_locale(Number($('date-locale').value));
 const dateTypography=$('date-typography').checked;
 wasm.gallery_date_typography(Number(dateTypography));
 wasm.gallery_date_display_pattern(Number($('date-display-pattern').value),Number($('date-appearance').value));
 const today=new Date();wasm.gallery_calendar_today(today.getFullYear(),today.getMonth()+1,today.getDate());
 wasm.gallery_density(density);
 const choiceTypography=$('choice-typography').checked;
 const listBounded=selected.name==='List'&&$('list-bounded').checked;
 wasm.gallery_choice_typography(Number(choiceTypography));
 wasm.gallery_list_bounded(Number(listBounded));
 wasm.gallery_selection_mode(Number($('selection-mode').value));
 wasm.gallery_combobox_dialog(Number(choiceDialog&&selected.name==='Combobox'));
 wasm.gallery_select_dialog(Number(choiceDialog&&selected.name==='Select'));
 const frameReducedMotion=reducedMotion.matches;
 const now=performance.now();wasm.gallery_time(now/1000,(now-lastTime)/1000,Number(frameReducedMotion));lastTime=now;
 if(['Video','VideoPlayer'].includes(selected.name))videoHost.sync();
 const story=orderedTime?83:selected.name==='Menu'&&$('menu-kind').value==='1'?47:selected.example?80:stories[selected.name];
 const checkboxGradient=story===stories.Checkbox&&checkboxBackgroundControl.checked;
 const switchGradient=story===stories.Switch&&switchBackgroundControl.checked;
 const toggleGradient=story===stories.Toggle&&toggleBackgroundControl.checked;
 const radioGradient=story===stories.Radio&&radioBackgroundControl.checked;
 const sliderGradient=story===stories.Slider&&sliderBackgroundControl.checked&&
   !wasm.gallery_slider_stats(12);
 const progressGradient=story===stories.Progress&&progressShape===0&&progressBackgroundControl.checked;
 const backgroundFrame=story===stories.Button&&buttonBackgroundControl.checked||
   checkboxGradient||switchGradient||toggleGradient||radioGradient||sliderGradient||progressGradient||
   (story===stories.Command&&$('command-surface-style').checked);
 const scale=backgroundFrame||shapedFonts?Math.fround(dpr):dpr;
 const physicalWidth=Math.round(width*scale);
 let physicalHeight=Math.round(height*scale);
 if(backgroundFrame&&(physicalWidth<1||physicalHeight<1||physicalWidth>16384||physicalHeight>16384||
    physicalWidth*physicalHeight>8*1024*1024))throw Error('CUI background target capacity');
 if(!wasm.gallery_backgrounds_negotiate(backgroundFrame?CUI_DRAW_V2:0,backgroundFrame?CUI_BACKGROUND_CENTER_RGBA8:0))
  throw Error('CUI background version mismatch');
 ctx.setTransform(scale,0,0,scale,0,0);
 if(!wasm.gallery_frame(story,theme,Number($('disabled').checked),width,height))throw Error(`CUI layout failed (error ${wasm.gallery_error()})`);
 if(wasm.gallery_draw_version()!==(backgroundFrame?CUI_DRAW_V2:1))throw Error('Unexpected CUI draw version');
 if(typographyPreview){
  height=Math.max(height,Math.ceil(wasm.gallery_typography_bottom()+24));
  canvas.style.height=`${height}px`;
  physicalHeight=Math.round(height*scale);
 }
 sheetInput.disabled=selected.name==='Sheet'&&Boolean(wasm.gallery_surface_open(2));
 applyTouchPageFallback();
 const commandCount=wasm.gallery_count();let meshVertices=0;
 if(commandCount>131072)throw Error('CUI mesh command capacity');
 const commands=Array.from({length:commandCount},(_,i)=>{
  const type=wasm.gallery_command(i,0);
  if(type===CUI_BACKGROUND_COMMAND&&backgroundFrame)return {type:'background'};
  if(!Number.isInteger(type)||type<0||type>8)throw Error('Unsupported CUI draw command');
  if(shapedFonts&&type===2)return {type:'shapedText'};
  if(type===6){
   const n=wasm.gallery_command(i,71);
   if(!Number.isSafeInteger(n)||n<=0||n%3||n>262144-meshVertices)throw Error('CUI mesh vertex capacity');
   meshVertices+=n;
   return {type:'mesh',mesh:{vertexCount:n,originX:wasm.gallery_command(i,72),originY:wasm.gallery_command(i,73),scale:wasm.gallery_command(i,74),color:Array.from({length:4},(_,j)=>wasm.gallery_command(i,75+j)),vertices:Array.from({length:n*4},(_,j)=>wasm.gallery_command(i,79+j))}};
  }
  return(type===7||type===8)?{type:type===8?'insetShadow':'shadow',values:Array.from({length:16},(_,field)=>wasm.gallery_shadow_value(i,field))}
   :type===3?{type:'clipPush',bounds:[1,2,3,4].map(field=>wasm.gallery_command(i,field))}
   :type===4?{type:'clipPop'}:{type:'other'};
 });
 const prepared=shadowRenderer.prepare(commands,ctx,width,height);
 const meshes=meshRenderer.prepare(commands,ctx,width,height);
 const backgrounds=backgroundFrame?prepareBackgrounds(wasm,commands,physicalWidth,physicalHeight,scale):null;
 const shaped=shapedTextRenderer?.prepare(commands,physicalWidth,physicalHeight,scale);
 if(backgroundFrame)backgroundCanvas??=new OffscreenCanvas(1,1);
 else backgroundCanvas=null;
 const destination=backgroundCanvas??canvas;
 if(destination.width!==physicalWidth)destination.width=physicalWidth;
 if(destination.height!==physicalHeight)destination.height=physicalHeight;
 const paint=destination.getContext('2d');
 if(backgroundFrame){
  paint.setTransform(1,0,0,1,0,0);
  paint.clearRect(0,0,physicalWidth,physicalHeight);
 }
 paint.setTransform(scale,0,0,scale,0,0);
 if(!backgroundFrame)paint.clearRect(0,0,width,height);
 paint.save();
 paint.textAlign='left';
 const clips=[];
 const paragraphDirections=new Map();
 for(let i=0;i<commandCount;i++){
  const f=n=>wasm.gallery_command(i,n);const type=f(0),x=f(1),y=f(2),w=f(3),h=f(4);
  if(type===3){paint.save();paint.beginPath();paint.rect(x,y,w,h);paint.clip();clips.push([x,y,w,h]);continue;}
  if(type===4){if(clips.length){paint.restore();clips.pop();}continue;}
  if(type===6||type===7||type===8||type===CUI_BACKGROUND_COMMAND||(type===2&&shaped)){
   // Prepared physical masks own clipping; a fractional browser
   // clip would incorrectly trim covered boundary pixels.
   for(let n=0;n<clips.length;n++)paint.restore();
   (type===CUI_BACKGROUND_COMMAND?backgrounds:type===6?meshes:type===2?shaped:prepared).draw(i,paint,{unclipped:true});
   for(const bounds of clips){paint.save();paint.beginPath();paint.rect(...bounds);paint.clip();}
   continue;
  }
  paint.fillStyle=paint.strokeStyle=`rgba(${f(5)},${f(6)},${f(7)},${f(8)/255})`;
  if(type===2){
   const size=f(11),weight=f(22),italic=!!f(23),monospace=!!f(24),familyId=wasm.gallery_command_family(i)>>>0;
   setCanvasFont(paint,size,weight,italic,monospace,familyId);
   const baseline=textBaselineOffset(size,weight,italic,monospace,familyId);
   paint.textBaseline=baseline===null?'top':'alphabetic';
   const start=wasm.gallery_command_text(i),length=wasm.gallery_command_length(i),text=stringAt(start,length);
   const paragraph=wasm.gallery_command_paragraph(i),extent=paragraph&&wasm.gallery_command_paragraph_length(i);
   if(extent&&(paragraph!==start||extent!==length)){
    const key=paragraph+':'+extent;
    if(!paragraphDirections.has(key))paragraphDirections.set(key,canvasParagraphDirection(stringAt(paragraph,extent)));
    paint.direction=paragraphDirections.get(key);
   }else paint.direction=canvasParagraphDirection(text);
   if(f(25)===1){
    const gradient={x0:f(26),y0:f(27),x1:f(28),y1:f(29),stops:Array.from({length:f(30)},(_,s)=>Array.from({length:5},(_,v)=>f(31+s*5+v)))};
    paintGradientText(paint,text,x,y+(baseline??0),gradient,clips);
   }else if(f(25)===0)paint.fillText(text,x,y+(baseline??0));
   else throw Error('Unsupported CUI text paint');
  }
  else if(w>0&&h>0){
   const radii=(f(12)?[f(13),f(14),f(16),f(15)]:[f(9),f(9),f(9),f(9)]).map(r=>Math.min(Math.max(0,r),Math.min(w,h)/2));
   if(type===5){paintBitmap(i,x,y,w,h,radii,paint);continue;}
   paint.beginPath();paint.roundRect(x,y,w,h,radii);
   if(type===1){
    const [left,right,top,bottom]=(f(17)?[f(18),f(19),f(20),f(21)]:[f(10),f(10),f(10),f(10)]).map(e=>Math.max(0,e));
    const innerWidth=w-left-right,innerHeight=h-top-bottom;
    if(innerWidth>0&&innerHeight>0){
     const inner=[{x:radii[0]-left,y:radii[0]-top},{x:radii[1]-right,y:radii[1]-top},{x:radii[2]-right,y:radii[2]-bottom},{x:radii[3]-left,y:radii[3]-bottom}].map(r=>({x:Math.max(0,r.x),y:Math.max(0,r.y)}));
     paint.roundRect(x+left,y+top,innerWidth,innerHeight,inner);
    }
    paint.fill('evenodd');
   }else paint.fill();
  }
 }
 while(clips.length){paint.restore();clips.pop();}
 paint.restore();
 if(backgroundFrame){
  if(canvas.width!==physicalWidth)canvas.width=physicalWidth;
  if(canvas.height!==physicalHeight)canvas.height=physicalHeight;
  ctx.save();
  ctx.setTransform(1,0,0,1,0,0);
  ctx.globalCompositeOperation='copy';
  ctx.drawImage(backgroundCanvas,0,0);
  ctx.restore();
  ctx.setTransform(scale,0,0,scale,0,0);
 }
 // Release the old input before reconciling a scope that may remove its DOM parent.
 const textConfig=galleryTextTargetConfig();
 if(secureInput.element&&!secureInput.matchesSession(textConfig))releaseTextTarget();
 canvas.style.cursor=['default','pointer','text','ew-resize','ns-resize','move','not-allowed','crosshair','grab','grabbing','zoom-in','zoom-out','wait','help'][wasm.gallery_cursor()]||'default';
 syncSemantics();
 if(textConfig)syncTextTarget(textConfig);
 if(['Video','VideoPlayer'].includes(selected.name))videoHost.drain();
 if(selected.name==='Button'||selected.name==='Input'){
  const mode=Number($(selected.name==='Button'?'button-collection':'input-mode').value);
  const focusMode=Number(buttonFocusControl.value);
  const defaultUsage=selected.name==='Button'?snippets.Button.replace('CUI_BUTTON_FOCUS_VARIANT',
      buttonFocusModes[focusMode]):snippets.Input;
  $('snippet').textContent=selectedUsage(selected.name,mode,Number($('design-size').value),$('disabled').checked,focusMode,controlShadowsEnabled())||defaultUsage;
 }
 if(selected.name==='Icon'){
  const followsText=iconLayoutControl.value==='4';
  $('snippet').textContent=followsText
      ? iconTextDefaultsUsage(['check','bell','arrow-right'][Number($('icon-choice').value)],
          $('icon-rotate').checked,$('icon-color').checked)
      : snippets.Icon;
 }
 if(selected.name==='Rating')$('snippet').textContent=ratingUsage(designScale,$('disabled').checked,
     $('rating-shape').value==='1',$('rating-half').checked,$('rating-preview').checked);
 if(disclosure)$('snippet').textContent=disclosureMode===7?disclosureScopedUsage(accordion,designScale):
     styledDisclosureHeadings?disclosureHeadingUsage(accordion,disclosureMode===6):snippets[selected.name];
 if(pagination)$('snippet').textContent=paginationUsage(designScale,$('disabled').checked,paginationMode,paginationPages,paginationFrench,paginationCustom);
 if(['Checkbox','Switch','Toggle'].includes(selected.name))$('snippet').textContent=snippets[selected.name];
 if(controlShadowsEnabled()&&(['Checkbox','Switch','Slider'].includes(selected.name)||
    selected.name==='Button'&&$('button-collection').value==='0'))
  $('snippet').textContent=controlShadowUsage(selected.name,Number($('control-size').value),Number($('design-size').value),buttonFocusModes[Number(buttonFocusControl.value)]);
 if(checkboxGradient)
  $('snippet').textContent=checkboxGradientUsage(designScale,Number($('control-size').value),
    $('disabled').checked,$('choice-required').checked,$('choice-invalid').checked,$('choice-skip-tab').checked);
 else if(switchGradient)
  $('snippet').textContent=switchGradientUsage(designScale,$('disabled').checked);
 else if(toggleGradient)
  $('snippet').textContent=toggleGradientUsage(designScale,Number($('control-size').value),
    $('toggle-variant').value==='1',$('toggle-segmented').checked,$('toggle-selection').value==='1',
    $('disabled').checked);
 else if(progressGradient)
  $('snippet').textContent=progressGradientUsage(designScale,Number($('control-size').value),
    $('progress-mode').value==='1');
 else if(story===stories.Button&&backgroundFrame)
  $('snippet').textContent=buttonGradientUsage(Number($('button-collection').value),
      designScale,$('disabled').checked,Number(buttonFocusControl.value));
 if(selected.name==='Radio') {
  const standalone=$('radio-mode').value==='1';
  for(const id of ['radio-tab-order-control','radio-styled-cards-control'])$(id).hidden=standalone;
  controlShadowLabel.hidden=standalone;
  $('radio-accept-control').hidden=!standalone;
  $('radio-requests').hidden=!standalone;
  $('radio-requests').textContent=`Requests: ${wasm.gallery_radio_stat(1)} · Accepted: ${wasm.gallery_radio_stat(2)} · Checked: ${Boolean(wasm.gallery_radio_stat(3))}`;
 }
 if(radioGradient)
  $('snippet').textContent=radioGradientUsage(designScale,Number($('control-size').value),
    $('disabled').checked,$('radio-mode').value==='1',$('radio-accept').checked);
 else if(selected.name==='Radio')$('snippet').textContent=$('radio-mode').value==='1'?radioControlledUsage:$('radio-styled-cards').checked?radioStyledUsage:
  controlShadowsEnabled()?controlShadowUsage('Radio',Number($('control-size').value),designScale):snippets.Radio;
 if(selected.name==='Slider'&&!wasm.gallery_slider_stats(12))$('snippet').textContent=sliderUsage(...sliderValues(),$('disabled').checked,controlShadowsEnabled(),sliderGradient,designSizeToken());
 if(selected.name==='Tabs')$('snippet').textContent=$('tabs-reorder').checked?tabsReorderUsage:$('tabs-typography').checked?'__CUI_TABS_TYPOGRAPHY__':snippets.Tabs;
 if(selected.name==='Spinner')$('snippet').textContent=spinnerUsage(...['size','icon','color','easing','sizing','rem'].map(k=>Number($('spinner-'+k).value)));
 if(timeField)$('snippet').textContent=timeFieldUsage(designScale,orderedTime);
 if(selected.name==='Tooltip')$('snippet').textContent=tooltipUsage(Number($('tooltip-preview').value));
 if(selected.name==='HoverCard')$('snippet').textContent=hoverCardUsage(Number($('hover-policy').value),Number($('hover-preview').value),Number($('hover-appearance').value),Number($('hover-anchor').value));
 if(selected.name==='Settings'){
  $('settings-reveal-workspace').disabled=settingsWorkspaces&&!wasm.gallery_settings_stats(13);
  $('snippet').textContent=settingsWorkspaces?settingsWorkspaceExample:settingsAlertDescriptionExample;
 }
 if(selected.name==='Input Group'&&$('group-mode').value==='5')$('snippet').textContent='__CUI_INPUT_GROUP_TYPOGRAPHY__';
 if(selected.name==='Command')$('snippet').textContent=$('command-surface-style').checked?'__CUI_COMMAND_SURFACE__':$('command-large-text').checked?'__CUI_COMMAND_TEXT_ROLES__':$('command-details').checked?'__CUI_COMMAND_PANES__':$('command-modal').checked?'__CUI_COMMAND_OWNER__':snippets.Command;
 if(selected.name==='Message')$('snippet').textContent=$('message-large-type').checked?'__CUI_MESSAGE_TYPOGRAPHY__':snippets.Message;
 if(selected.name==='Toolbar')$('snippet').textContent=$('toolbar-serif').checked?'__CUI_TOOLBAR_TYPOGRAPHY__':snippets.Toolbar;
 if(['Dock','StatusBar','TitleBar'].includes(selected.name)){
  const usage=selected.name==='Dock'&&$('dock-title-mode').checked?
   snippets.Dock.replace('.tab_height = 32', '.panel_style = CUI_DOCK_PANEL_AUTO, .tab_height = 32'):snippets[selected.name];
  $('snippet').textContent=$('chrome-typography').checked?scopedTypographyUsage(usage,20,28):usage;
 }
 if(selected.name==='Sidebar')$('snippet').textContent=$('sidebar-large-text').checked?'__CUI_SIDEBAR_TYPOGRAPHY__':snippets.Sidebar;
 if(selected.name==='TextView'){
  const usage=readingTypography||Number(textTrackingControl.value)
   ?'__CUI_TEXT_VIEW_READING_PANE__':snippets.TextView;
  if($('snippet').textContent!==usage)$('snippet').textContent=usage;
 }
 if(selected.name==='Carousel')$('snippet').textContent=carouselBasisUsage(carouselVisible,carouselVertical,carouselLooping,designScale);
 if(selected.name==='Resizable')$('snippet').textContent=resizableUsage($('resizable-nested').checked);
 if(selected.name==='VirtualList')$('snippet').textContent=
  $('virtual-axis').value==='2'?virtualInboxUsage:snippets.VirtualList;
 if(selected.name==='DataTable'){
  const mode=$('table-mode').value;
  $('snippet').textContent=mode==='7'?windowDataTableUsage:mode==='6'?summaryDataTableUsage:mode==='5'?pagedDataTableUsage:
    mode==='4'?liveDataTableUsage:
    mode==='1'?composedDataTableUsage:snippets.DataTable;
 }
 if(selected.name==='Stepper') {
  for(const k of ['density','icons','design'])$('stepper-'+k).parentElement.hidden=$('stepper-mode').value==='0';
  $('snippet').textContent=stepperUsage(...stepperValues(),$('disabled').checked,stepperType.value==='1');
 }
 const cursor=controlCursor.hidden?'':controlCursorChoices.find(([value])=>value===Number(controlCursor.value))[2];
 if(selected.name==='DropdownButton')$('snippet').textContent=dropdownUsage(Number($('dropdown-paint').value),$('dropdown-shadow').checked,...['names','order','skip','toggle'].map(k=>Number($('dropdown-'+k).value)),cursor,choiceTypography);
 if(selected.name==='DatePicker')$('snippet').textContent=wasm.gallery_control_stats(9)?dateTimeSnippet(Boolean(wasm.gallery_control_stats(10)),Boolean(wasm.gallery_control_stats(11)),Boolean(wasm.gallery_control_stats(13)),dateTypography,cursor):wasm.gallery_control_stats(7)?dateActionsSnippet(Boolean(wasm.gallery_control_stats(8)),dateTypography,cursor):datePickerSnippet(Boolean(wasm.gallery_control_stats(24)),Boolean(wasm.gallery_control_stats(25)),dateTypography,cursor);
 if(selected.name==='Calendar')$('snippet').textContent=dateTypography?dateTypographySnippet+snippets.Calendar+'\ncui_end_box(ui);':snippets.Calendar;
 if(selected.name==='ColorPicker')$('snippet').textContent=colorPickerPopupUsage(designSizeToken());
 if(choiceDialog)$('snippet').textContent=choiceDialogUsage(selected.name==='Select',$('selection-mode').value==='1',cursor,choiceTypography);
 else if(['Select','Combobox','List'].includes(selected.name)){
  const name=selected.name,multiple=$('selection-mode').value==='1';
  let body=snippets[name];
  if(listBounded)body='options.visible_count = 4;\noptions.visible_begin = state.first_visible;\n'+
      body.replace('items, 3','items, count');
  if(multiple){
   body=body.replace(`cui_${name.toLowerCase()}(`,`cui_${name.toLowerCase()}_multi(`)
            .replace('&selection','selected');
   if(name==='Combobox')body='bool filtered_selected[4];\n'+body.replace('scratch, 4','scratch, filtered_selected, 4');
  }
  $('snippet').textContent=(choiceTypography?scopedTypographyUsage(body):body)+
      choiceCursorUsage(cursor,'id','items',name==='Combobox'?'4':'3');
 }
 else if(selected.name==='Menu')$('snippet').textContent=snippets.Menu+choiceCursorUsage(cursor,'id','entries','count');
 if(selected.name==='Questionnaire')$('snippet').textContent=questionnairePresentationUsage(Number(questionnairePresentationControl.value))||questionnaireProgressUsage(Number($('questionnaire-progress').value))||snippets.Questionnaire;
 if(selected.name==='Popover'){
  if($('popover-modal').checked&&!wasm.gallery_surface_open(0))$('popover-modal').checked=false;
  $('snippet').textContent=popoverUsage();
 }
 if(selected.name==='Checkbox')$('checkbox-state').value=String(wasm.gallery_checkbox_state(-1));
 if(selected.name==='Sidebar')$('sidebar-collapsed').checked=Boolean(wasm.gallery_sidebar_stats(0));
 if(selected.name==='Attachment'){
  $('attachment-status').value=String(wasm.gallery_attachment_stats(9));
  $('snippet').textContent=attachmentComposed?attachmentSlotsUsage:snippets.Attachment;
 }
 if(cursor&&selected.name==='NumberInput'){
  $('snippet').textContent+=`
(void)cui_set_cursor(ui, id, CUI_CURSOR_${cursor});
(void)cui_set_cursor(ui, cui_numeric_part_id(id, 1), CUI_CURSOR_${cursor});
(void)cui_set_cursor(ui, cui_numeric_part_id(id, 2), CUI_CURSOR_${cursor});`;
 }else if(cursor&&selected.name!=='DatePicker'&&!choiceCursorStories.has(selected.name)){
  $('snippet').textContent+=`
/* After submitting the control, using its semantic ID:
 * cui_set_cursor(ui, control_id, CUI_CURSOR_${cursor});
 */`;
 }
 $('table-selection').value=String(wasm.gallery_table_selection_mode(-1));
 window.cuiGallery.renderedReducedMotion=frameReducedMotion;
 window.cuiGallery.renderedComponent=selected.name;window.cuiGallery.frame=(window.cuiGallery.frame||0)+1;
 if(wasm.gallery_clipboard_request())void readGalleryClipboard();
 if(wasm.gallery_redraw())requestFrame();
 const wake=wasm.gallery_next_wake();if(wake>0)wakeTimer=setTimeout(requestFrame,Math.max(1,Math.ceil(wake*1000-performance.now())));
 const tabsLayout=Number($('tabs-mode').value);
 const reorderHelp=selected.name==='Tabs'&&$('tabs-reorder').checked
  ? ' · Reorder by dragging or with Alt+Shift+'+(tabsLayout===2?'Up or Down':'Left or Right')+
    (tabsLayout?' · Hold a dragged tab near an edge to scroll':'') : '';
 const inputHelp=selected.name==='Plot'&&!plotViewportActive()?'':' · Mouse, Tab, Enter / Space and arrow keys';
 const textProfileNote=shapedTextFailed?' · Shaped text unavailable. Using Canvas text.':'';
 $('preview-note').textContent=`${modelStories.has(selected.name)?'Partial base model · ':''}${wasm.gallery_count()} draw commands · ${wasm.gallery_semantic_count()} semantic nodes${inputHelp}${reorderHelp}${textProfileNote}`;
}
function startClipboardWrite(ticket,pointer,length){
 if(typeof navigator.clipboard?.writeText!=='function')return 0;
 const finish=copied=>{
  if(selected?.name==='Clipboard'&&wasm.gallery_clipboard_complete(ticket,copied))requestFrame();
 };
 try {
  const text=stringAt(pointer,length);
  void Promise.resolve(navigator.clipboard.writeText(text)).then(()=>finish(1),()=>finish(0));
  return 1;
 }catch{return 0;}
}
async function readGalleryClipboard(){
 let okay=1,text;
 try{text=`Read: ${(await navigator.clipboard.readText()).slice(0,128)}`;}
 catch{okay=0;text='';}
 if(selected?.name!=='Clipboard')return;
 const bytes=encoder.encode(text),pointer=wasm.malloc(bytes.length+1);
 if(!pointer)return;
 new Uint8Array(wasm.memory.buffer,pointer,bytes.length).set(bytes);
 wasm.gallery_clipboard_result(okay,pointer,bytes.length);wasm.free(pointer);requestFrame();
}
const semanticNodes = new Map();
let semanticStory = null;
const roles=['','button','checkbox','switch','radio','slider','textbox','text','tab','group','tablist','tabpanel','list','listbox','option','menu','menuitem','dialog','alert','status','img','progressbar','tree','treeitem','menuitemcheckbox','menuitemradio','table','row','cell','columnheader','gridcell','grid','scrollbar','rowheader','rowgroup','alertdialog','link','listitem','log','toolbar','separator','region','radiogroup','group','spinbutton'];
const timeInputRole=43;
const semanticModalRoot=2,semanticModalBlocked=3;
const editableRangeMode=2;
const interactiveRoles=[1,2,3,4,5,6,8,14,16,23,24,25,29,30,32,33,36];
function semanticTextValue(i){
 return stringAt(wasm.gallery_semantic_text_value(i),wasm.gallery_semantic_text_value_length(i));
}
function syncSpinbutton(element,index){
 const f=n=>wasm.gallery_semantic(index,n);
 element.setAttribute('role','spinbutton');
 for(const [name,value] of [
  ['valuenow',f(8)],['valuemin',f(12)],['valuemax',f(13)],
  ['valuetext',semanticTextValue(index)],['readonly',Boolean(f(26))],
  ['disabled',Boolean(f(5))]
 ])element.setAttribute(`aria-${name}`,String(value));
}
function orderedValueRequest(index){
 const id=wasm.gallery_semantic_id(index);
 return value=>{
  if(!orderedTimeField()||value.length>64||
     !/^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?$/.test(value))return;
  if(wasm.gallery_accessibility_set_value(index,id,Number(value)))requestFrame();
 };
}
function setSemanticIdRef(element,attribute,id){
 if(element.getAttribute(attribute)===id)return;
 if(id)element.setAttribute(attribute,id);else element.removeAttribute(attribute);
}
function syncManagedRange(element,index,id,writable){
 const f=field=>wasm.gallery_semantic(index,field);
 const minimum=String(f(12)),maximum=String(f(13));
 if(element.min!==minimum)element.min=minimum;
 if(element.max!==maximum)element.max=maximum;
 const confirmed=f(8);
 if(Math.fround(element.valueAsNumber)!==confirmed)element.value=String(confirmed);
 element.disabled=!writable;
 element.oninput=()=>{
  if(!element.isConnected||semanticStory!==selected?.name)return;
  if(writable&&wasm.gallery_accessibility_set_value(index,id,element.valueAsNumber))requestFrame();
  else element.value=String(confirmed);
 };
}
function syncSemantics(){
 const root=$('accessible'),seen=new Set(),entries=[];
 const trappedSheet=selected.name==='Sheet'&&sheetInput.value==='2'&&Boolean(wasm.gallery_keyboard_trapped());
 let hasScrollablePanel=false,modalRoot=null;
 if(semanticStory!==selected.name){root.replaceChildren();semanticNodes.clear();semanticStory=selected.name;}
 for(let i=0;i<wasm.gallery_semantic_count();i++){
  const f=n=>wasm.gallery_semantic(i,n),baseRole=roles[f(0)],modalState=f(40);
  if(f(17)&&(f(20)>0||f(21)>0))hasScrollablePanel=true;
  if(!baseRole||modalState===semanticModalBlocked)continue;
  const popupKind=f(41),expandable=Boolean(f(42));
  const editableCombo=baseRole==='textbox'&&popupKind===2;
  const role=editableCombo?'combobox':baseRole;
  const semanticId=wasm.gallery_semantic_id(i),id=`cui-semantic-${semanticId}`;seen.add(id);
  const controls=wasm.gallery_semantic_controls(i),rangeMode=f(44);
  const rangeIdentity=rangeMode?`${controls}:${f(16)}`:undefined;
  const spinEditable=role==='spinbutton'&&Boolean(f(45));
  const spinIdentity=spinEditable?`${wasm.gallery_semantic_parent(i)}:${f(12)}:${f(13)}`:undefined;
  if(modalState===semanticModalRoot)modalRoot=id;
  let el=semanticNodes.get(id);
  if(el&&(el.dataset.rangeIdentity!==rangeIdentity||el.dataset.spinIdentity!==spinIdentity)){el.remove();el=null;}
  if(!el){
   el=document.createElement(rangeMode||spinEditable?'input':interactiveRoles.includes(f(0))&&!['treeitem','columnheader','combobox','scrollbar'].includes(role)?'button':'div');
   el.id=id;
   if(rangeMode){
    el.type='range';el.step='any';el.tabIndex=-1;el.dataset.rangeIdentity=rangeIdentity;
    el.style.pointerEvents='none';
    el.style.writingMode=f(16)===2?'vertical-lr':'horizontal-tb';
   }else if(spinEditable){
    el.type='text';el.autocomplete='off';el.tabIndex=-1;el.dataset.spinIdentity=spinIdentity;
   }else if(el.tagName==='BUTTON'){el.type='button';el.tabIndex=-1;}
   semanticNodes.set(id,el);
  }
  if(role==='text'||rangeMode)el.removeAttribute('role');else el.setAttribute('role',role);
  const name=stringAt(wasm.gallery_semantic_name(i),wasm.gallery_semantic_length(i));
  const popup=['','menu','listbox','dialog'][popupKind];
  const commandQuery=selected.name==='Command'&&role==='textbox'&&controls!==0n;
  if(role==='text')el.textContent=name;
  el.setAttribute('aria-label',name);
  const orderedFocus=f(0)===timeInputRole||role==='spinbutton';
  const readonlyTextbox=role==='textbox'&&f(26);
  const activeMirror=secureInput.element?.dataset.cuiSemanticId===id;
  const choiceRow=(role==='tab'||role==='option')&&f(34)||role.startsWith('menuitem');
  const componentLink=['DropdownButton','TextView'].includes(selected.name)&&role==='link';
  const treeControl=['Tree','Sidebar','Settings'].includes(selected.name)&&(role==='treeitem'||role==='button');
  const settingsField=selected.name==='Settings'&&['switch','checkbox'].includes(role);
  const clipboardButton=selected.name==='Clipboard'&&name==='Copy text'&&role==='button';
  const disclosureControl=selected.name==='Accordion'||selected.name==='Collapsible';
  const scrollbar=role==='scrollbar';
  const tableControl=(selected.name==='DataTable'&&['grid','columnheader','rowheader','gridcell'].includes(role))||
   (selected.name==='Table'&&role==='button');
  if(((orderedFocus||commandQuery||editableCombo||readonlyTextbox)&&!activeMirror||choiceRow||componentLink||treeControl||settingsField||disclosureControl||tableControl||trappedSheet||scrollbar||rangeMode)&&f(38)){
   el.tabIndex=-1;
   el.onfocus=()=>{
    if(el.isConnected&&semanticStory===selected?.name&&wasm.gallery_accessibility_focus(i)){
     canvas.focus({preventScroll:true});
     requestFrame();
    }
   };
   el.onkeydown=null;
  }else if(!activeMirror&&!orderedFocus&&!trappedSheet&&f(33)&&el.tagName!=='BUTTON'){
   el.tabIndex=-1;el.setAttribute('aria-disabled',String(Boolean(f(5))));
   el.onfocus=()=>{if(el.isConnected&&!f(5)){wasm.gallery_focus(i);requestFrame();}};
   el.onkeydown=e=>{
    if(!el.isConnected)return;
    const key=keyIdentity(e.key);
    if(key&&!f(5)){e.preventDefault();wasm.gallery_keyboard_event(3,key,mods(e),Number(e.repeat),Number(e.isComposing),Number(role==='textbox'&&plainCharacterInput(e)));requestFrame();}
   };
  }else{if(el.tagName!=='BUTTON'&&!rangeMode&&!spinEditable)el.removeAttribute('tabindex');el.onfocus=null;el.onkeydown=null;}
  const description=f(0)===timeInputRole?semanticTextValue(i):
   stringAt(wasm.gallery_semantic_description(i),wasm.gallery_semantic_description_length(i));
  if(description)el.setAttribute('aria-description',description);else el.removeAttribute('aria-description');
  if(tableControl){
   if(el.tagName!=='BUTTON')el.onclick=f(34)?e=>{e.stopPropagation();if(el.isConnected&&wasm.gallery_accessibility_activate(i))requestFrame();}:null;
   el.setAttribute('aria-disabled',String(Boolean(f(5))));
  }
  if(el.tagName==='BUTTON'){if(el.textContent!==name)el.textContent=name;el.disabled=Boolean(f(5));el.onclick=e=>{
   e.stopPropagation();
   if(!el.isConnected)return;
   if(choiceRow||componentLink||treeControl||settingsField||tableControl||trappedSheet||expandable||clipboardButton){
    if(wasm.gallery_accessibility_activate(i)){
     if(popup==='dialog')canvas.focus({preventScroll:true});
     requestFrame();
    }
    return;
   }
   wasm.gallery_event(1,f(1)+f(3)/2,f(2)+f(4)/2,0,0,0,0,1);
   wasm.gallery_event(2,f(1)+f(3)/2,f(2)+f(4)/2,0,0,0,0,1);requestFrame();
  };}
  else el.setAttribute('aria-label',name);
  if(['checkbox','switch','radio','menuitemcheckbox','menuitemradio'].includes(role))el.setAttribute('aria-checked',role==='checkbox'&&f(8)===2?'mixed':String(Boolean(f(6))));
  if(['checkbox','radio'].includes(role)){el.setAttribute('aria-required',String(Boolean(f(27))));el.setAttribute('aria-invalid',String(Boolean(f(28))));}
  if(role==='button'&&f(43))el.setAttribute('aria-pressed',String(Boolean(f(6))));else el.removeAttribute('aria-pressed');
  el.setAttribute('aria-busy',String(Boolean(f(14))));
  if(['listbox','tree','grid'].includes(role))el.setAttribute('aria-multiselectable',String(Boolean(f(15))));
  if(role==='treeitem'){
   el.onclick=e=>{e.stopPropagation();if(el.isConnected&&wasm.gallery_accessibility_activate(i))requestFrame();};
   el.setAttribute('aria-level',String(f(30)||f(8)+1));
   el.setAttribute('aria-disabled',String(Boolean(f(5))));
  }
  if(['treeitem','radio','checkbox','option'].includes(role)){if(f(31))el.setAttribute('aria-posinset',String(f(31)));else el.removeAttribute('aria-posinset');if(f(32))el.setAttribute('aria-setsize',String(f(32)));else el.removeAttribute('aria-setsize');}
  if(role==='tab'||role==='option'||role==='treeitem')el.setAttribute('aria-selected',String(Boolean(f(11))));
  if(f(16))el.setAttribute('aria-orientation',f(16)===2?'vertical':'horizontal');else el.removeAttribute('aria-orientation');
  if(role==='separator'){
   for(const [attribute,field] of [['aria-valuenow',8],['aria-valuemin',12],['aria-valuemax',13]]){
    if(f(33)||f(13)>f(12))el.setAttribute(attribute,String(f(field)));else el.removeAttribute(attribute);
   }
  }
  for(const [field,attribute] of [[22,'aria-rowindex'],[23,'aria-colindex'],[24,'aria-rowcount'],[25,'aria-colcount']]){if(f(field)||(field>=24&&['grid','table'].includes(role)))el.setAttribute(attribute,String(f(field)));else el.removeAttribute(attribute);}
  const columnSpan=['cell','gridcell','columnheader','rowheader'].includes(role)?f(39):0;
  if(columnSpan>1)el.setAttribute('aria-colspan',String(columnSpan));else el.removeAttribute('aria-colspan');
  if(role==='gridcell'||role==='columnheader'||role==='row'||role==='rowheader')el.setAttribute('aria-selected',String(Boolean(f(11))));
  if(role==='columnheader')el.setAttribute('aria-sort',f(8)===1?'ascending':f(8)===2?'descending':'none');
  if((role==='dialog'||role==='alertdialog')&&!trappedSheet){
   el.setAttribute('aria-modal',String(modalState===semanticModalRoot));
  }else el.removeAttribute('aria-modal');
  if(role==='textbox'){el.setAttribute('aria-readonly',String(Boolean(f(26))));el.setAttribute('aria-required',String(Boolean(f(27))));el.setAttribute('aria-invalid',String(Boolean(f(28))));el.setAttribute('aria-multiline',String(Boolean(f(29))));}
  if(editableCombo){el.setAttribute('aria-autocomplete','list');el.setAttribute('aria-disabled',String(Boolean(f(5))));el.setAttribute('aria-invalid',String(Boolean(f(28))));}
  if(role==='progressbar'){el.setAttribute('aria-valuemin',String(f(12)));el.setAttribute('aria-valuemax',String(f(13)));if(f(14))el.removeAttribute('aria-valuenow');else el.setAttribute('aria-valuenow',String(f(8)));}
  if(rangeMode)syncManagedRange(el,i,semanticId,rangeMode===editableRangeMode);
  else if(role==='slider'||role==='scrollbar'){el.setAttribute('aria-valuenow',String(f(8)));el.setAttribute('aria-valuemin',String(f(12)));el.setAttribute('aria-valuemax',String(f(13)));}
  if(scrollbar)el.setAttribute('aria-disabled',String(Boolean(f(5))));
  if(role==='spinbutton'){
   syncSpinbutton(el,i);
   if(spinEditable){
    const confirmed=String(f(8)),replace=orderedValueRequest(i);
    if(el.value!==confirmed)el.value=confirmed;
    el.oninput=event=>{
     if(!el.isConnected)return;
     if(el.getAttribute('aria-hidden')!=='true'&&!(event instanceof InputEvent))replace(el.value);
     el.value=confirmed;
    };
   }
  }else if(role==='slider'&&selected.name==='VideoPlayer'&&name==='Volume')el.setAttribute('aria-valuetext',description);
  else el.removeAttribute('aria-valuetext');
  setSemanticIdRef(el,'aria-hidden',activeMirror?'true':null);
  if(popup)el.setAttribute('aria-haspopup',popup);else el.removeAttribute('aria-haspopup');
  if(expandable)el.setAttribute('aria-expanded',String(Boolean(f(10))));else el.removeAttribute('aria-expanded');
  const activeOption=baseRole==='textbox'||role==='group'?wasm.gallery_semantic_active_option(i):0n;
  entries.push({el,parent:`cui-semantic-${wasm.gallery_semantic_parent(i)}`,controls:`cui-semantic-${controls}`,labelledBy:`cui-semantic-${wasm.gallery_semantic_labelled_by(i)}`,activeOption:`cui-semantic-${activeOption}`});
 }
 // A wrapped toolbar can move the canvas when a popup closes on pointer down.
 // Keep the input coordinates stable until the captured gesture ends.
 if(!pageTouches.size&&hoverPointerCapture===null)
  for(const id of ['scrollbar-policy','scrollbar-width','scrollbar-radius','scrollbar-track-control'])$(id).hidden=!hasScrollablePanel;
 for(const [id,el] of semanticNodes)if(!seen.has(id)){el.remove();semanticNodes.delete(id);}
 // Portaled content can lose its semantic parent when the background is omitted.
 for(const entry of entries){
  if(entry.el.id===modalRoot)entry.parent=null;
  else if(!seen.has(entry.parent))entry.parent=modalRoot;
 }
 const byId=new Map(entries.map(entry=>[entry.el.id,entry]));
 const depth=(entry,visited=new Set())=>{if(visited.has(entry.el.id))return 0;visited.add(entry.el.id);const parent=byId.get(entry.parent);return parent?1+depth(parent,visited):0;};
 entries.sort((a,b)=>depth(a)-depth(b));
 // A native range is a leaf. Rating marks keep their own actionable mirrors
 // beside the range under the nearest ancestor that can contain children.
 for(const entry of entries){
  const parent=byId.get(entry.parent);
  if(parent?.el.dataset.rangeIdentity!==undefined)entry.parent=parent.parent;
 }
 const positions=new Map();
 for(const {el,parent,controls,labelledBy,activeOption} of entries){
  const container=seen.has(parent)?semanticNodes.get(parent):root;
  if(container===el||el.contains(container))throw Error(`semantic cycle: ${el.id} (${el.getAttribute('role')}) parent ${parent} (${container.getAttribute('role')}); logical ${byId.get(parent)?.parent}; existing ${Array.from({length:8},(_,i)=>{let node=container;for(let j=0;j<i;j++)node=node?.parentElement;return node?.id}).join('>')}`);
  let position=positions.get(container)||0;
  if(container.children[position]===secureInput.element)position++;
  const reference=container.children[position];
  if(reference!==el)container.insertBefore(el,reference||null);positions.set(container,position+1);
  if(seen.has(controls))el.setAttribute('aria-controls',controls);else el.removeAttribute('aria-controls');
  if(seen.has(labelledBy))el.setAttribute('aria-labelledby',labelledBy);else el.removeAttribute('aria-labelledby');
  setSemanticIdRef(el,'aria-activedescendant',seen.has(activeOption)?activeOption:null);
 }
}
function fuzzyScore(value,query){
 const name=value.toLowerCase(),needle=query.trim().toLowerCase();if(!needle)return 0;
 let cursor=0,score=0,previous=-2;
 for(const character of needle){const found=name.indexOf(character,cursor);if(found<0)return -1;score+=found===previous+1?4:1;score+=found===0||' -_'.includes(name[found-1])?3:0;previous=found;cursor=found+1;}
 return score-(name.length-needle.length)*.04;
}
function navigation(){
 const query=$('search').value, nav=$('catalog');
 if(nav.dataset.query!==query){
  nav.dataset.query=query;nav.replaceChildren();let category='';
  const results=[...catalog.components,...(catalog.extensions||[])].map(item=>({item,score:fuzzyScore(item.name,query)})).filter(result=>result.score>=0);
  if(query.trim())results.sort((a,b)=>b.score-a.score||a.item.name.localeCompare(b.item.name));
  for(const {item} of results){
   if(!query.trim()&&item.category!==category){category=item.category;const h=document.createElement('h3');h.textContent=category.replaceAll('_',' ');nav.append(h);}
   const a=document.createElement('a');a.href=`#${encodeURIComponent(item.name)}`;
   const text=document.createElement('span');text.textContent=item.name;const dot=document.createElement('span');dot.className=`dot ${item.name in stories?'live':''}`;dot.title=item.name in stories?'Live browser story':'Browser story pending';a.append(text,dot);nav.append(a);
  }
  if(!results.length){const empty=document.createElement('p');empty.className='nav-empty';empty.textContent='No matching components';nav.append(empty);}
 }
 const activeHash='#'+encodeURIComponent(selected?.name??'');
 for(const link of nav.querySelectorAll('a')){
  const active=link.hash===activeHash;
  link.classList.toggle('active',active);
  if(active)link.setAttribute('aria-current','page');
  else link.removeAttribute('aria-current');
 }
}
$('catalog').addEventListener('click',event=>{
 const link=event.target instanceof Element?event.target.closest('a'):null;
 if(!selected||!link||event.defaultPrevented||event.button!==0||event.altKey||event.ctrlKey||event.metaKey||event.shiftKey)return;
 // Deep Pages routes set <base> to the site root for assets. Updating the
 // history directly keeps the current document and skips fragment scrolling.
 event.preventDefault();
 if(link.hash===location.hash)return;
 const scrollTop=window.scrollY;
 const address=new URL(location.href);
 address.hash=link.hash;
 history.pushState(null,'',address.href);
 cancelPageTouches();
 route();
 requestAnimationFrame(()=>{
  if(location.hash===link.hash)window.scrollTo({top:scrollTop,behavior:'instant'});
 });
});
function docsNavigation(active){
 const nav=$('docs-nav');nav.replaceChildren();
 const query=$('search').value.trim().toLowerCase();
 if(query){
  const words=query.split(/\s+/);
  const results=documents.filter(doc=>words.every(word=>(doc.title+' '+doc.description+' '+doc.keywords+' '+(doc.symbols||[]).join(' ')).toLowerCase().includes(word))).sort((a,b)=>Number(a.historical)-Number(b.historical));
  for(const doc of results){const link=document.createElement('a');link.href='#docs/'+doc.slug;link.textContent=doc.title+(doc.historical?' (historical)':'');nav.append(link);}
  if(!results.length){const empty=document.createElement('p');empty.textContent='No matching documentation';nav.append(empty);}
  return;
 }
 for(const category of ['Getting started','Guides','Components','Development']){
  const entries=documents.filter(doc=>doc.category===category);if(!entries.length)continue;
  const h=document.createElement('h3');h.textContent=category;nav.append(h);
  for(const doc of entries){const link=document.createElement('a');link.href=`#docs/${doc.slug}`;link.textContent=doc.title;link.classList.toggle('active',doc.slug===active);if(doc.slug===active)link.setAttribute('aria-current','page');nav.append(link);}
 }
}

async function loadComponentApi(component){
 const header = component.public_header?.split('/').pop();
 const primary = header ? './headers/' + header : '';
 const extraHeaders = (component.usage?.additional_public_headers || []).map(
  path => './headers/' + path.split('/').pop()
 );
 const documented = new Set(component.usage?.api_symbols || []);
 $('component-header').href = primary || galleryAsset('api-index.json');
 const extensionLinks = $('component-extension-headers');
 extensionLinks.replaceChildren();
 for (const path of extraHeaders) {
  if (path === primary) continue;
  const link = document.createElement('a');
  link.href = path;
  link.textContent = path.split('/').pop();
  extensionLinks.append(document.createTextNode(' · '), link);
 }
 $('component-declarations').textContent='Loading matching header declarations…';
 try{if(!apiIndex){const response=await fetch(galleryAsset('api-index.json'));if(!response.ok)throw Error('Cannot load API index');apiIndex=(await response.json()).symbols;}
  const declarations = apiIndex.filter(symbol => symbol.header === primary ||
   (extraHeaders.includes(symbol.header) && documented.has(symbol.name)));
  if (selected?.name === component.name) {
   $('component-declarations').textContent = declarations.map(symbol => symbol.declaration)
    .join('\n\n') || 'See the downloadable header for types and declarations.';
  }
 }catch(error){if(selected?.name===component.name)$('component-declarations').textContent=error.message;}
}
async function loadIconCatalog(){
 if(!iconCatalog){try{const response=await fetch(galleryAsset('icons.json'));if(!response.ok)throw Error('Icon catalog unavailable');iconCatalog=(await response.json()).icons;}catch(error){$('icon-catalog-count').textContent=error.message;return;}}
 renderIconCatalog();
}
function renderIconCatalog(){
 if(!iconCatalog)return;
 const query=$('icon-catalog-search').value.trim().toLowerCase(),embedded=$('icon-catalog-embedded').checked;
 const matches=iconCatalog.filter(icon=>(!embedded||icon.embedded)&&icon.name.includes(query));
 $('icon-catalog-count').textContent=`${matches.length} matching icons; showing ${Math.min(60,matches.length)}. Narrow the search for more.`;
 const results=$('icon-catalog-results');results.replaceChildren();
 for(const icon of matches.slice(0,60)){
  const row=document.createElement('div');row.className='icon-catalog-row';
  const name=document.createElement('code');name.textContent=icon.name;
  const status=document.createElement('span');status.textContent=icon.embedded?'Embedded by default':'Requires loader or full-assets build';
  const copy=document.createElement('button');copy.type='button';copy.textContent='Copy C';copy.setAttribute('aria-label',`Copy ${icon.name} C example`);
  copy.addEventListener('click',()=>copyCode(copy,`/* Active frame; stable nonzero id and theme supplied by your app.${icon.embedded?'':' Requires a host loader or CUI_ICON_ALL_ASSETS=1.'} */\ncui_icon_error error = cui_icon_named(ui, id, &theme, cui_string("${icon.name}"),\n    (cui_icon_options){0});\nif (error != CUI_ICON_OK) { /* Report error or render your fallback. */ }`));
  row.append(name,status,copy);results.append(row);
 }
}
$('icon-catalog-search').addEventListener('input',renderIconCatalog);
$('icon-catalog-embedded').addEventListener('change',renderIconCatalog);

function route(){
 if(!window.cuiGallery)return;
 shapedTextRenderer?.clear();
 if(!['Video','VideoPlayer'].includes(location.hash.slice(1)||document.body.dataset.route))videoHost.stop();
 const raw=location.hash.slice(1)||document.body.dataset.route||'home';
 if((raw==='home'||raw.startsWith('docs/'))&&secureInput.element){
  releaseTextTarget(false);
  wasm.gallery_focus(0xffffffff);
 }
 document.body.classList.toggle('home-route',raw==='home');
 if(!raw||raw==='home'){
  sliderControls.hidden=true;stepperControls.hidden=true;resetStepperControls();selected=null;$('home-page').hidden=false;$('docs-page').hidden=true;$('gallery-page').hidden=true;$('catalog').hidden=false;$('docs-nav').hidden=true;
  document.title='CUI · Portable C11 UI';shareRoute('', 'home',document.title,'Beautiful interfaces. Plain C. Build native C11 apps with CUI: portable layout, themed components, explicit state, a source starter and live WebAssembly examples.');navigation();document.body.classList.remove('menu-open');return;
 }
 if(raw.startsWith('docs/')){
  const parts=raw.slice(5).split('/');let slug,anchor;
  try{slug=decodeURIComponent(parts[0]);anchor=decodeURIComponent(parts.slice(1).join('/'));}catch{slug='getting-started';anchor='';}
  const doc=documents.find(entry=>entry.slug===slug)||documents.find(entry=>entry.slug==='getting-started');
  sliderControls.hidden=true;stepperControls.hidden=true;resetStepperControls();selected=null;$('home-page').hidden=true;$('docs-page').hidden=false;$('gallery-page').hidden=true;$('catalog').hidden=true;$('docs-nav').hidden=false;
  $('docs-title').textContent=doc.title;$('docs-content').innerHTML=doc.html;$('docs-source').href=doc.source;
  $('docs-markdown').href=doc.markdown||'./llms.txt';
  $('docs-historical').hidden=!doc.historical;
  let alternate=document.querySelector('link[rel=alternate][type="text/markdown"]');
  if(!alternate){alternate=document.createElement('link');alternate.rel='alternate';alternate.type='text/markdown';document.head.append(alternate);}
  alternate.href=doc.markdown||'./llms.txt';
  for(const code of $('docs-content').querySelectorAll('pre>code')){
   const button=document.createElement('button');button.type='button';button.className='docs-copy';button.textContent='Copy';button.setAttribute('aria-label','Copy code block');
   button.addEventListener('click',()=>copyCode(button,code.textContent));code.parentElement.classList.add('copyable');code.parentElement.prepend(button);
  }
  document.title=`${doc.title} · CUI`;shareRoute(`docs/${doc.slug}/`,raw,document.title,($('docs-content').querySelector('p')?.textContent||doc.title).trim().slice(0,180));docsNavigation(doc.slug);document.body.classList.remove('menu-open');
  if(anchor)requestAnimationFrame(()=>document.getElementById(`doc-${anchor}`)?.scrollIntoView());else requestAnimationFrame(()=>window.scrollTo(0,0));
  return;
 }
 $('home-page').hidden=true;$('docs-page').hidden=true;$('gallery-page').hidden=false;$('catalog').hidden=false;$('docs-nav').hidden=true;
 selectComponent();
}
let screenColorRequest=null;
function screenColorControls(message=''){
 const active=selected?.name==='ColorPicker',supported=isSecureContext&&typeof window.EyeDropper==='function';
 $('screen-color').hidden=!active;$('screen-color-status').hidden=!active;
 $('screen-color').disabled=!supported||$('disabled').checked||Boolean(screenColorRequest);
 $('screen-color-status').textContent=message||(!supported?'Screen picking is unavailable in this browser.':screenColorRequest?'Choose a pixel; Escape cancels.':'');
}
async function pickScreenColor(){
 if(selected?.name!=='ColorPicker'||$('screen-color').disabled)return;
 const controller=new AbortController();screenColorRequest=controller;screenColorControls();
 try{
  // Call open inside this trusted click, before any await or C frame scheduling.
  const result=await new window.EyeDropper().open({signal:controller.signal});
  if(screenColorRequest!==controller)return;
  if(!/^#[0-9a-f]{6}$/i.test(result?.sRGBHex||''))throw new Error('Invalid color');
  if(selected?.name!=='ColorPicker'||$('disabled').checked)return;
  wasm.gallery_screen_color(parseInt(result.sRGBHex.slice(1),16));requestFrame();
  screenColorControls(`Selected ${result.sRGBHex.toUpperCase()}.`);
 }catch(error){
  if(screenColorRequest===controller)screenColorControls(error?.name==='AbortError'?'Color picking cancelled.':'Unable to pick a screen color.');
 }finally{
  if(screenColorRequest===controller){screenColorRequest=null;const message=$('screen-color-status').textContent;screenColorControls(message);}
 }
}
function cancelScreenColor(){if(screenColorRequest){const request=screenColorRequest;screenColorRequest=null;request.abort();}screenColorControls();}
$('screen-color').addEventListener('click',pickScreenColor);
const exampleDescriptor={name:'Northstar workspace',description:'Try Northstar, a CUI workspace with responsive navigation, an account menu, pricing and editable settings. Build the same app from C source.',example:true,status:'tested',public_header:'examples/composed_apps/app.h',reference_url:'https://github.com/mattmezza/cui/tree/main/examples/composed_apps',features:[],limitations:['Session-local demo state; sign-in and pricing actions are examples without a server.','Native Linux/X11 and portable headless interactions are validated; other native platforms remain unverified.'],usage:{composition:'Application model + immediate frame composition',state_ownership:'Retain composed_app until its draw lists finish rendering.',interaction:'Pass app_callback to composed_app_create for navigation, session, plan and save events.',usage:'Open Overview, try a plan CTA, use the account menu, then edit and save workspace settings.',docs:['docs/COMPOSED_APPS.md']}};

function selectComponent(){
 let name='Button';try{name=decodeURIComponent(location.hash.slice(1)||document.body.dataset.route)||'Button';}catch{/* Malformed percent escapes select the default component. */}selected=name==='examples/northstar'?exampleDescriptor:[...catalog.components,...(catalog.extensions||[])].find(c=>c.name===name)||catalog.components.find(c=>c.name==='Button');
 if(selected.name==='Theme')loadWidthDemoFont();
 if(['Video','VideoPlayer'].includes(selected.name))videoHost.start(selected.name);else videoHost.stop();
 document.title=`${selected.name} · CUI`;shareRoute(selected.example?'examples/northstar/':`components/${componentSlug(selected.name)}/`,selected.example?'examples/northstar':encodeURIComponent(selected.name),document.title,selected.description||`Explore CUI ${selected.name}: its C11 API, interactive WebAssembly example, application-owned state and implementation scope. Complete component coverage remains in progress.`); $('name').textContent=selected.name; $('status').textContent=selected.status.replaceAll('_',' ');
 syncTextProfileLink();
 const live=selected.example||selected.name in stories;
 window.cuiGallery.renderedComponent=live?'':selected.name;
 if(modelStories.has(selected.name))$('status').textContent+=' / base model'; $('preview-card').hidden=!live; $('pending').hidden=live;
 $('description').textContent=selected.description||(live?`Explore ${selected.name.toLowerCase()} through the same CUI core, base behavior and theme used by native applications.`:`${selected.name} is part of the 78-family component catalog.`);
 if(modelStories.has(selected.name))$('description').textContent='Interactive demonstration of the implemented base model. The complete styled component remains pending.';
 $('pending-message').textContent=selected.status==='not_started'?'Implementation and browser story are pending. This entry stays visible to preserve the complete component scope.':'Repository implementation exists for part of this entry. A browser story is pending; see implementation scope and source for details.';
 $('snippet').textContent=(selected.example?'/* Retain app across frames. Include examples/composed_apps/app.h. */\ncomposed_app *app = composed_app_create(on_app_event, user);\n/* Between frames, before cui_begin_frame: */\ncomposed_app_set_theme(app, &theme);\n/* Between cui_begin_frame and cui_end_frame: */\ncomposed_app_scene(ui, app, width, height);\n/* At shutdown, after rendering the last draw list: */\ncomposed_app_destroy(app);':snippets[selected.name])||(live?`/* See the public ${selected.public_header || 'component'} API. */`:'/* No complete styled browser example yet. */');
 $('source').href=`https://github.com/mattmezza/cui/${selected.public_header?'blob/main/'+selected.public_header:'blob/main/docs/gpui-parity.json'}`;

 sliderControls.hidden=selected.name!=='Slider';resetSliderControls();
 skeletonControls.hidden=selected.name!=='Skeleton';
 skeletonLayout.value='0';skeletonState.value='1';skeletonRem.value='16';
 skeletonAppearance.value='0';skeletonAppearance.hidden=false;
 $('skeleton-source').hidden=selected.name!=='Skeleton';
 $('density').hidden=selected.name==='Skeleton';
 controlCursor.hidden=!controlCursorStories.has(selected.name);
 controlCursor.value='-1';
 $('disabled').parentElement.hidden=selected.name==='Skeleton';
 stepperControls.hidden=selected.name!=='Stepper';resetStepperControls();
 $('tooltip-preview').hidden=selected.name!=='Tooltip';
 $('hover-policy').hidden=selected.name!=='HoverCard';
 $('hover-preview').hidden=$('hover-policy').hidden;
 $('hover-appearance').hidden=$('hover-policy').hidden;
 $('hover-anchor').hidden=$('hover-policy').hidden;
 for(const id of ['spinner-size','spinner-icon','spinner-color','spinner-easing','spinner-sizing','spinner-rem'])$(id).hidden=selected.name!=='Spinner';
 $('icon-catalog-panel').hidden=selected.name!=='Icon';if(selected.name==='Icon')loadIconCatalog();
 loadComponentApi(selected);
 const usage=selected.usage;
 $('component-composition').textContent=usage?.composition||'Immediate frame composition';
 $('component-state').textContent=usage?.state_ownership||'Retain application values between frames.';
 $('component-events').textContent=usage?.interaction||'Use the linked guide for the example callbacks.';
 $('component-usage-note').textContent=usage?.usage||'';
 $('component-guides').replaceChildren();for(const path of new Set([...(usage?.docs||[]),...(selected.name==='Theme'?['docs/TEXT_GRADIENT.md']:selected.name==='Spinner'?['docs/SPINNER.md']:[])])){const doc=documents.find(d=>d.source.endsWith('/'+path));if(doc){const a=document.createElement('a');a.href='#docs/'+doc.slug;a.textContent=doc.title;$('component-guides').append(a,document.createTextNode(' '));}}

 $('features').replaceChildren();for(const feature of selected.features){const row=document.createElement('tr'),name=document.createElement('td'),status=document.createElement('td');name.textContent=feature.name;status.textContent=feature.status.replaceAll('_',' ');status.className=feature.status;row.append(name,status);$('features').append(row);}
 $('limitations').replaceChildren();for(const message of [...selected.limitations,...(live?['Canvas text uses the browser system font; native FreeType / HarfBuzz rendering is separate.','Browser semantics are experimental; native IME candidate UI and a complete platform accessibility bridge vary by host.']:[])]){const li=document.createElement('li');li.textContent=message;$('limitations').append(li);}
 $('table-pin').hidden=selected.name!=='DataTable';$('table-pin').value='0';
 $('table-mode').hidden=selected.name!=='DataTable';$('table-mode').value='0';
 $('table-selection').hidden=selected.name!=='DataTable';$('table-selection').value='2';
 $('table-custom-header-control').hidden=selected.name!=='Table';$('table-custom-header').checked=true;
 $('table-merged-cells-control').hidden=selected.name!=='Table';$('table-merged-cells').checked=false;
 $('table-cell-styles-control').hidden=selected.name!=='Table';$('table-cell-styles').checked=false;
 $('table-striped-control').hidden=!['Table','DataTable'].includes(selected.name);$('table-striped').checked=true;
 $('surface-variant').hidden=selected.name!=='Sheet';$('surface-variant').value='0';
 sheetAppearance.hidden=selected.name!=='Sheet';sheetAppearance.value='0';
 sheetPlacement.hidden=selected.name!=='Sheet';sheetPlacement.value='0';
 sheetInput.hidden=selected.name!=='Sheet';sheetInput.value='0';
 sheetHeader.hidden=selected.name!=='Sheet';sheetHeader.value='0';
 sheetTypeControl.hidden=sheetHeader.hidden;sheetLargeType.checked=false;
 dialogBodyControl.hidden=selected.name!=='Dialog';dialogLongBody.checked=false;
 dialogBackdrop.hidden=!['Dialog','AlertDialog'].includes(selected.name);dialogBackdrop.value='0';
 dialogTypeControl.hidden=dialogBackdrop.hidden;dialogLargeType.checked=false;
 popoverControls.hidden=selected.name!=='Popover';
 for(const [id,value] of [['mode','0'],['trigger','0'],['anchor','0'],['offset','8'],['rem','16'],['opacity','1']])$('popover-'+id).value=value;
 for(const id of ['custom-offset','edge','inert','modal'])$('popover-'+id).checked=false;
 $('popover-arrow').checked=true;
 $('disclosure-mode').hidden=!['Accordion','Collapsible'].includes(selected.name);$('disclosure-mode').value='0';
 $('disclosure-nested').hidden=selected.name!=='Accordion';
 $('disclosure-multiple-control').hidden=selected.name!=='Accordion';$('disclosure-multiple').checked=false;
 for(const id of ['avatar-source','avatar-palette-control','avatar-hue','avatar-placeholder','avatar-rem'])$(id).hidden=selected.name!=='Avatar';
 $('avatar-source').value='1';$('avatar-palette').checked=true;$('avatar-hue').value='-1';$('avatar-placeholder').value='0';$('avatar-rem').value='16';
 for(const id of ['message-alignment','message-variant','message-inset','message-avatar-control','message-large-type-control'])$(id).hidden=selected.name!=='Message';
 $('checkbox-state').hidden=selected.name!=='Checkbox';
 for(const id of ['settings-size','settings-variant','settings-example'])$(id).hidden=selected.name!=='Settings';
 $('settings-reveal-workspace').hidden=selected.name!=='Settings'||$('settings-example').value!=='1';
 for(const id of ['carousel-axis','carousel-loop-control','carousel-visible'])$(id).hidden=selected.name!=='Carousel';
 for(const id of ['speech-size','speech-unavailable-control'])$(id).hidden=selected.name!=='Speech';
 for(const id of ['questionnaire-presentation','questionnaire-progress','questionnaire-size','questionnaire-shortcuts-control','questionnaire-numbers-control','questionnaire-custom-control'])$(id).hidden=selected.name!=='Questionnaire';
 questionnairePresentationControl.value='0';$('questionnaire-progress').value='0';$('questionnaire-size').value='0';$('questionnaire-shortcuts').checked=true;$('questionnaire-numbers').checked=false;$('questionnaire-custom').checked=false;
 $('speech-size').value='0';$('speech-unavailable').checked=false;
 for(const id of ['chart-kind','chart-curve','chart-dots-control','chart-labels-control','chart-value-axis-control','chart-large-axis-control','chart-series-legend-control','chart-animate-control','chart-custom-rows-control','chart-tooltip-appearance'])$(id).hidden=selected.name!=='Chart';
 $('chart-kind').value='0';$('chart-curve').value='0';$('chart-dots').checked=false;$('chart-labels').checked=false;$('chart-value-axis').checked=false;$('chart-large-axis').checked=false;$('chart-series-legend').checked=false;$('chart-animate').checked=false;$('chart-custom-rows').checked=false;$('chart-tooltip-appearance').value='0';
 for(const id of ['text-view-format','text-view-scroll-control','text-view-fade-control','text-view-reading-type-control','motion-duration','motion-stagger','motion-easing'])$(id).hidden=selected.name!=='TextView';
 $('motion-duration').value='0.35';$('motion-stagger').value='0';$('motion-easing').value='0';$('text-view-format').value='0';$('text-view-scroll').checked=false;$('text-view-fade').checked=false;$('text-view-reading-type').checked=false;
 for(const id of ['command-modal-control','command-loading-control','command-filterable-control','command-details-control','command-large-text-control','command-surface-style-control'])$(id).hidden=selected.name!=='Command';
 $('control-size').hidden=!['Button','Checkbox','Radio','Switch','Toggle','Badge','Progress','Form','Input Group','OtpInput','Tag','Attachment','Select','Combobox','Textarea','Input','NumberInput'].includes(selected.name);
 $('control-size').value='0';
 $('control-size').disabled=false;
 $('plot-mode').hidden=selected.name!=='Plot';$('plot-mode').value='0';
 $('plot-pan-axes').hidden=selected.name!=='Plot';$('plot-pan-axes').value='0';
 $('plot-large-axis-control').hidden=selected.name!=='Plot';$('plot-large-axis').checked=false;
 $('virtual-axis').hidden=selected.name!=='VirtualList';$('virtual-axis').value='0';
 $('pagination-custom-control').hidden=selected.name!=='Pagination';$('pagination-custom').checked=false;
 $('pagination-height-control').hidden=true;$('pagination-height').value='52';$('pagination-height').disabled=true;
 for(const id of ['rating-shape','rating-half-control','rating-preview-control'])$(id).hidden=selected.name!=='Rating';
 $('rating-shape').value='0';$('rating-half').checked=false;$('rating-preview').checked=true;
 $('pagination-mode').hidden=selected.name!=='Pagination';$('pagination-mode').value='0';
 $('pagination-visible-pages').hidden=true;$('pagination-visible-pages').value='5';
 $('pagination-language').hidden=selected.name!=='Pagination';$('pagination-language').value='en';
 $('time-field-tab-mode').hidden=selected.name!=='TimeField';$('time-field-tab-mode').value='segments';
 for(const id of ['effect-angle','effect-blur','effect-opacity','text-family','text-size','text-weight','text-italic-control','text-paint'])$(id).hidden=selected.name!=='Theme';textPaintControl.value='0';$('effect-angle').value='35';$('effect-blur').value='0';$('effect-opacity').value='1';
 textAlignmentControl.hidden=true;textAlignmentControl.value='-1';
 textWrapControl.hidden=true;textWrapControl.value='0';
 textLineHeightControl.hidden=true;textLineHeightControl.value='0';
 textTrackingControl.hidden=true;textTrackingControl.value='0';
 syncShapedTypography();
 $('design-size').hidden=!['Button','Checkbox','Radio','Switch','Toggle','Slider','Input','List','Select','Combobox','Menu','Textarea','NumberInput','Pagination','Rating','Form','Input Group','OtpInput','DropdownButton','Badge','Tag','Attachment','Progress','Settings','Tabs','DescriptionList','Icon','Toolbar','Questionnaire','Speech','Table','Avatar','TimeField','DatePicker','ColorPicker','Accordion','Collapsible','Carousel','Clipboard'].includes(selected.name);$('design-size').value='3';$('control-size').hidden=$('control-size').hidden||!$('design-size').hidden;
 badgeLayout.hidden=selected.name!=='Badge';badgeLayout.value='0';
 if(!badgeLayout.hidden)syncBadgeControls();
 for(const id of ['design-radius','design-spacing'])$(id).hidden=!['Button','Checkbox','Radio','Switch','Toggle','Input','Theme'].includes(selected.name);
 $('design-radius').value='-1';$('design-spacing').value='-1';
 for(const id of ['choice-required-control','choice-invalid-control','choice-skip-tab-control'])$(id).hidden=!['Checkbox','Radio'].includes(selected.name);
 $('radio-mode').hidden=selected.name!=='Radio';
 $('radio-mode').value='0';
 $('radio-accept-control').hidden=true;
 $('radio-requests').hidden=true;
 $('radio-tab-order-control').hidden=selected.name!=='Radio';
 $('radio-styled-cards-control').hidden=selected.name!=='Radio';
 for(const id of ['switch-side-control','switch-color-control'])$(id).hidden=selected.name!=='Switch';
 for(const id of ['toggle-variant','toggle-segmented-control','toggle-selection'])$(id).hidden=selected.name!=='Toggle';
 for(const id of ['image-state','image-fit','image-grayscale-control','image-opacity-control'])$(id).hidden=selected.name!=='Image';
 for(const id of ['attachment-status','attachment-vertical-control','attachment-composed-control'])$(id).hidden=selected.name!=='Attachment';
 $('attachment-status').hidden||=$('attachment-composed').checked;
 for(const id of ['description-columns','description-size','description-vertical-control','description-plain-control'])$(id).hidden=selected.name!=='DescriptionList';
 $('description-columns').value='3';$('description-size').value='0';$('description-vertical').checked=false;$('description-plain').checked=false;
 for(const id of ['status-right-control','status-custom-control'])$(id).hidden=selected.name!=='StatusBar';
 $('status-right').checked=true;$('status-custom').checked=false;
 $('chrome-typography-control').hidden=!['Dock','StatusBar','TitleBar'].includes(selected.name);
 $('chrome-typography').checked=false;
 $('dock-title-mode-control').hidden=selected.name!=='Dock';
 $('dock-title-mode').checked=false;
 for(const id of ['resizable-nested-control','resizable-vertical-control','resizable-disabled-control'])$(id).hidden=selected.name!=='Resizable';
 $('date-locale').hidden=!['Calendar','DatePicker'].includes(selected.name);$('date-locale').value='-1';
 $('date-typography-control').hidden=$('date-locale').hidden;$('date-typography').checked=false;
 for(const id of ['date-display-pattern','date-appearance']){$(id).hidden=selected.name!=='DatePicker';$(id).value='0';}
 $('resizable-nested').checked=false;$('resizable-vertical').checked=false;$('resizable-disabled').checked=false;
 for(const id of ['icon-choice','icon-size','icon-rotate-control','icon-color-control','icon-layout'])$(id).hidden=selected.name!=='Icon';
 $('icon-choice').value='0';$('icon-size').value='3';$('icon-rotate').checked=false;$('icon-color').checked=false;
 iconLayoutControl.value='0';
 for(const id of ['toolbar-size','toolbar-grouped-control','toolbar-input-control','toolbar-serif-control'])$(id).hidden=selected.name!=='Toolbar';
 $('toolbar-size').value='2';$('toolbar-grouped').checked=true;$('toolbar-input').checked=true;$('toolbar-serif').checked=false;
 for(const id of ['title-decoration','title-close-control','title-fullscreen-control'])$(id).hidden=selected.name!=='TitleBar';
 $('title-decoration').value='0';$('title-close').checked=false;$('title-fullscreen').checked=false;
 for(const id of ['sidebar-mode','sidebar-side','sidebar-collapsed-control','sidebar-large-text-control'])$(id).hidden=selected.name!=='Sidebar';
 $('sidebar-mode').value='0';$('sidebar-side').value='0';$('sidebar-collapsed').checked=false;$('sidebar-large-text').checked=false;
 for(const id of ['textarea-layout','textarea-rows','textarea-grow-control','textarea-readonly-control','textarea-nowrap-control'])$(id).hidden=selected.name!=='Textarea';
 textareaLayout.value='0';
 $('textarea-rows').value='4';$('textarea-grow').checked=false;$('textarea-readonly').checked=false;$('textarea-nowrap').checked=false;
 $('message-scrollbar-control').hidden=selected.name!=='MessageScroller';
 $('message-alignment').value='0';$('message-variant').value='1';$('message-inset').value='0';$('message-avatar').checked=true;$('message-scrollbar').checked=true;$('message-large-type').checked=false;
 for(const id of ['dropdown-names','dropdown-order','dropdown-skip','dropdown-toggle','dropdown-paint','dropdown-shadow-control','dropdown-variant','dropdown-size','dropdown-halves','dropdown-action','dropdown-anchor','dropdown-outline-control','dropdown-selected-control'])$(id).hidden=selected.name!=='DropdownButton';
 for(const k of ['names','order','skip','toggle'])$('dropdown-'+k).value='0';
 $('dropdown-paint').value='1';$('dropdown-shadow').checked=false;
 for(const k of ['variant','size','halves','action','anchor'])$('dropdown-'+k).value='0';$('dropdown-outline').checked=false;$('dropdown-selected').checked=false;
 for(const id of ['tabs-mode','tabs-size','tabs-variant','tabs-manual-control','tabs-reorder-control','tabs-typography-control'])$(id).hidden=selected.name!=='Tabs';
 $('tabs-mode').value='0';$('tabs-size').value='0';$('tabs-variant').value='1';$('tabs-manual').checked=false;$('tabs-reorder').checked=false;$('tabs-typography').checked=false;
 for(const id of ['settings-size','tabs-size','description-size','icon-size','toolbar-size','questionnaire-size','speech-size','dropdown-size'])$(id).hidden=true;
 cancelScreenColor();
 for(const id of ['progress-mode','progress-shape']){$(id).hidden=selected.name!=='Progress';$(id).value='0';}
 progressBackgroundControl.checked=false;
 $('shimmer-mode').hidden=selected.name!=='Shimmer';$('shimmer-mode').value='0';
 for(const id of ['notification-anchor','notification-kind','notification-autohide-control','notification-typography-control'])$(id).hidden=selected.name!=='Notification';
 $('notification-anchor').value='2';$('notification-kind').value='1';$('notification-autohide').checked=true;$('notification-typography').checked=false;
 for(const id of ['tag-variant','tag-color','tag-outline-control','tag-pill-control'])$(id).hidden=selected.name!=='Tag';
 $('tag-variant').value='0';$('tag-color').value='14';$('tag-outline').checked=false;$('tag-pill').checked=false;
 for(const id of ['marker-variant','marker-loading','marker-alignment','marker-icon-control'])$(id).hidden=selected.name!=='Marker';
 $('marker-variant').value='0';$('marker-loading').value='0';$('marker-alignment').value='0';$('marker-icon').checked=false;
 $('otp-groups').hidden=selected.name!=='OtpInput';$('otp-groups').value='2';
 $('otp-mask-control').hidden=selected.name!=='OtpInput';$('otp-mask').checked=false;
 $('group-mode').hidden=selected.name!=='Input Group';$('group-mode').value='0';
 $('form-mode').hidden=selected.name!=='Form';$('form-mode').value='0';
 formTypeControl.hidden=selected.name!=='Form';formLargeType.checked=false;
 noticeTypeControl.hidden=!['Alert','Bubble','Empty','GroupBox'].includes(selected.name);noticeLargeType.checked=false;
 $('button-collection').hidden=selected.name!=='Button';$('button-collection').value='0';
 buttonFocusControl.hidden=selected.name!=='Button';buttonFocusControl.value='1';
 buttonBackgroundLabel.hidden=selected.name!=='Button'||typeof OffscreenCanvas!=='function';
 buttonBackgroundControl.checked=false;
 checkboxBackgroundLabel.hidden=selected.name!=='Checkbox'||typeof OffscreenCanvas!=='function';
 checkboxBackgroundControl.checked=false;
 switchBackgroundLabel.hidden=selected.name!=='Switch'||typeof OffscreenCanvas!=='function';
 switchBackgroundControl.checked=false;
 toggleBackgroundLabel.hidden=selected.name!=='Toggle'||typeof OffscreenCanvas!=='function';
 toggleBackgroundControl.checked=false;
 radioBackgroundLabel.hidden=selected.name!=='Radio'||typeof OffscreenCanvas!=='function';
 radioBackgroundControl.checked=false;
 controlShadowLabel.hidden=!['Button','Checkbox','Radio','Switch','Slider'].includes(selected.name);controlShadowInput.checked=false;
 $('input-mode').hidden=selected.name!=='Input';$('input-mode').value='0';
 $('menu-kind').hidden=selected.name!=='Menu';$('menu-kind').value='0';
 $('choice-typography-control').hidden=!['List','Select','Combobox','DropdownButton'].includes(selected.name);
 $('choice-typography').checked=false;
 $('combobox-dialog-control').hidden=!['Select','Combobox'].includes(selected.name);$('combobox-dialog').checked=false;
 $('list-bounded-control').hidden=selected.name!=='List';$('list-bounded').checked=false;
 $('selection-mode').hidden=!['List','Select','Combobox','DataTable'].includes(selected.name);$('selection-mode').value='0';
 $('disabled').checked=false;document.body.classList.remove('menu-open');navigation();requestFrame();
}
let composing=false;
const boundImeTargets=new WeakSet();
const editClipboardStories=new Set(['Input','Input Group','Form','Textarea','Editor','Toolbar','Command','Combobox','NumberInput']);
const clipboardActions={c:'copy',x:'cut',v:'paste'};
const clipboardCommands={copy:0,cut:1,paste:2};
const clipboardByteLimit=64*1024;
let pendingClipboardKey=null, clipboardTransfer=null;

function deferClipboardKey(event,type){
 if(type!==3){
  if(event.key.toLowerCase()===pendingClipboardKey?.letter)pendingClipboardKey=null;
  return false;
 }
 pendingClipboardKey=null;
 if(!event.isTrusted||composing||event.isComposing||event.altKey||event.shiftKey||
    event.ctrlKey===event.metaKey||event.key.length!==1||!editClipboardStories.has(selected?.name))return false;
 const letter=event.key.toLowerCase(), action=clipboardActions[letter];
 if(!action||!focusedGalleryTextbox())return false;
 // Leave the browser's key default available so it can issue a trusted ClipboardEvent.
 pendingClipboardKey={letter,action,target:event.target,story:selected.name,key:keyIdentity(event.key),
                      modifiers:mods(event),repeat:Number(event.repeat)};
 return true;
}

function clipboardText(lengthPointer){
 const transfer=clipboardTransfer;
 if(!transfer?.length)return 0;
 new Uint32Array(wasm.memory.buffer,lengthPointer,1)[0]=transfer.length;
 transfer.event.preventDefault();
 return transfer.pointer;
}

function clipboardWrite(pointer,length){
 const transfer=clipboardTransfer;
 if(!transfer||transfer.event.type==='paste')return 0;
 try{
  transfer.event.clipboardData.setData('text/plain',stringAt(pointer,length));
  transfer.event.preventDefault();
  return 1;
 }catch{return 0;}
}

function queueDirectClipboard(event,selection,pointer,length){
 const packed=value=>{
  const [high,low]=value.split(':').map(BigInt);
  return (high<<32n)|low;
 };
 return withUtf8(encoder.encode(selection.committed),(expected,size)=>
  wasm.gallery_owned_clipboard(clipboardCommands[event.type],expected,size,selection.start,
   selection.end,pointer,length,packed(selection.owner),packed(selection.generation)));
}

function handleEditClipboard(event){
 if(clipboardTransfer||!event.isTrusted||event.defaultPrevented||!event.clipboardData||
    !event.cancelable||event.target!==document.activeElement)return;
 const pending=pendingClipboardKey;
 const key=pending?.action===event.type&&pending.story===selected?.name&&
    pending.target===event.target?pending:null;
 try{
  const selection=!key&&event.target===secureInput.element?secureInput.clipboardSelection():null;
  if(!key&&!selection)return;
  pendingClipboardKey=null;
  let bytes=new Uint8Array();
  if(event.type==='paste'){
   const value=event.clipboardData.getData('text/plain');
   if(!value||value.length>clipboardByteLimit){event.preventDefault();return;}
   bytes=encoder.encode(value);
   if(bytes.length>clipboardByteLimit){event.preventDefault();return;}
  }
  withUtf8(bytes,(pointer,length)=>{
   clipboardTransfer={event,pointer,length};
   try{
    if(key){
     // Preserve the original key for control-specific clipboard behavior.
     wasm.gallery_keyboard_event(3,key.key,key.modifiers,key.repeat,0,0);
     render();
    }else{
     event.preventDefault();
     if(queueDirectClipboard(event,selection,pointer,length))render();
    }
   }finally{
    clipboardTransfer=null;
    if(length)new Uint8Array(wasm.memory.buffer,pointer,length).fill(0);
   }
  });
 }catch(error){fatal(error);}
}
for(const type of ['copy','cut','paste'])document.addEventListener(type,handleEditClipboard);

function withUtf8(bytes, callback){
 const pointer=bytes.length?wasm.malloc(bytes.length):0;
 if(bytes.length&&!pointer)throw Error('CUI input allocation failed');
 try {if(bytes.length)new Uint8Array(wasm.memory.buffer,pointer,bytes.length).set(bytes);return callback(pointer,bytes.length);}
 finally {if(pointer)wasm.free(pointer);}
}
const secureInput=createSecureInputBridge({parent:document.body,id:'cui-ime-input',
 readonlyId:'cui-readonly-input',
 text:(bytes,owner,generation)=>withUtf8(bytes,(pointer,length)=>{
  queueOwnedInput(-1,pointer,length,0,0,owner,generation);
 }),
 composition:(kind,bytes,anchor,cursor,owner,generation)=>{
  composing=kind==='start'||kind==='update';
  const phase={start:0,update:1,commit:2,cancel:3}[kind];
  withUtf8(bytes,(pointer,length)=>{
   queueOwnedInput(phase,pointer,length,anchor,cursor,owner,generation);
  });
 },
 selection:(committed,anchor,cursor,owner,generation)=>{
  const [high,low]=owner.split(':').map(Number);
  const [generationHigh,generationLow]=generation.split(':').map(Number);
  return withUtf8(encoder.encode(committed),(pointer,length)=>
   wasm.gallery_owned_selection(pointer,length,anchor,cursor,low,high,generationLow,generationHigh));
 },
 key:event=>{handleCanvasKey(event,3);return event.defaultPrevented;},
 focusLost:(_owner,_generation,event)=>{
  composing=false;
  if(event.relatedTarget!==canvas||!orderedTimeField())wasm?.gallery_focus(0xffffffff);
 },changed:requestFrame});
function queueOwnedInput(phase,pointer,length,anchor,cursor,owner,generation){
 const [high,low]=owner.split(':').map(Number);
 const [generationHigh,generationLow]=generation.split(':').map(Number);
 wasm.gallery_owned_text(phase,pointer,length,anchor,cursor,low,high,generationLow,generationHigh);
}
function semanticIndex(id){
 for(let i=0;i<wasm.gallery_semantic_count();i++)
  if(wasm.gallery_semantic_id(i)===id)return i;
 return -1;
}
function orderedImeSemantics(segment){
 const parent=wasm.gallery_semantic_parent(segment);
 const field=semanticIndex(parent);
 if(field<0)return;
 const label=i=>stringAt(wasm.gallery_semantic_name(i),wasm.gallery_semantic_length(i));
 return element=>{
  syncSpinbutton(element,segment);
  element.dataset.cuiSemanticId=`cui-semantic-${wasm.gallery_semantic_id(segment)}`;
  element.setAttribute('aria-label',`${label(field)}, ${label(segment)}`);
  element.setAttribute('aria-description',semanticTextValue(field));
  element.setAttribute('aria-invalid',String(Boolean(wasm.gallery_semantic(field,28))));
 };
}
function selectionByteOffset(text,endpoint,multiline){
 let source=0,projected=0;
 while(projected<endpoint&&source<text.length){
  const unit=text.charCodeAt(source);
  if(multiline&&unit===13&&text.charCodeAt(source+1)===10){source+=2;projected++;}
  else{
   const width=unit>=0xd800&&unit<=0xdbff?2:1;
   source+=width;projected+=width;
  }
 }
 return projected===endpoint?encoder.encode(text.slice(0,source)).length:null;
}
function publicImeText(pointer,length,anchor,cursor,multiline,editableSelection=false){
 if(!pointer&&length)return;
 const decode=bytes=>publicTextDecoder.decode(new Uint8Array(wasm.memory.buffer,pointer,bytes));
 const text=decode(length);
 if(!multiline&&/[\r\n]/.test(text))return;
 const normalize=value=>multiline?value.replace(/\r\n?/g,'\n'):value;
 const from=normalize(decode(Math.min(length,anchor))).length;
 const to=normalize(decode(Math.min(length,cursor))).length;
 const result={value:normalize(text),start:Math.min(from,to),end:Math.max(from,to),
  direction:from>to?'backward':'forward'};
 if(editableSelection){
  result.committed=text;
  result.byteOffset=endpoint=>selectionByteOffset(text,endpoint,multiline);
 }
 return result;
}
function projectedText(snapshot,multiline,editableSelection){
 if(!snapshot)return;
 const [pointer,length,anchor,cursor]=new Uint32Array(wasm.memory.buffer,snapshot,4);
 return publicImeText(pointer,length,anchor,cursor,multiline,editableSelection);
}
function textboxTargetSemantics(input,anchor,config){
 const combo=anchor.getAttribute('role')==='combobox';
 const decorate=element=>{
  element.dataset.cuiSemanticId=anchor.id;
  setSemanticIdRef(element,'role',combo?'combobox':null);
  for(const attribute of ['aria-label','aria-labelledby','aria-description','aria-required',
   'aria-invalid','aria-controls','aria-activedescendant','aria-autocomplete','aria-haspopup','aria-expanded'])
   setSemanticIdRef(element,attribute,anchor.getAttribute(attribute));
 };
 let publicText=config.publicText;
 if(!config.readonly&&config.type===0&&config.purpose===0){
  publicText=projectedText(wasm.gallery_text_value(),config.multiline,true);
  if(!publicText&&combo&&selected.name==='Combobox'){
   publicText=publicImeText(wasm.gallery_semantic_text_value(input),wasm.gallery_semantic_text_value_length(input),
    wasm.gallery_combobox_query_selection(0),wasm.gallery_combobox_query_selection(1),false);
  }
 }
 const replaceValue=publicText&&!config.readonly&&selected.name==='NumberInput'?value=>{
  if(selected.name!=='NumberInput'||value.length>127)return;
  const [high,low]=config.generation.split(':').map(BigInt);
  withUtf8(encoder.encode(value),(p,n)=>{
   if(wasm.gallery_owned_replace(p,n,config.id,(high<<32n)|low))requestFrame();
  });
 }:undefined;
 return {anchor,decorate,publicText,replaceValue};
}
function galleryTextTargetConfig(){
 if(!wasm)return null;
 if(wasm.gallery_text_config(0)){
  const f=n=>wasm.gallery_text_config(n)>>>0;
  return {owner:`${f(2)}:${f(1)}`,generation:`${f(4)}:${f(3)}`,
   id:BigInt.asIntN(64,(BigInt(f(2))<<32n)|BigInt(f(1))),type:f(5),purpose:f(6),multiline:!!f(7)};
 }
 const snapshot=wasm.gallery_readonly_text_value();
 if(!snapshot)return null;
 const index=new Uint32Array(wasm.memory.buffer,snapshot,5)[4];
 const id=wasm.gallery_semantic_id(index),multiline=!!wasm.gallery_semantic(index,29);
 const publicText=projectedText(snapshot,multiline,false);
 return publicText?{owner:String(id),generation:'readonly',id,type:0,purpose:0,multiline,
  readonly:true,publicText}:null;
}
function releaseTextTarget(restoreFocus=true){
 const element=secureInput.element;
 if(!element)return;
 // Keep keyboard navigation on the canvas when the focused CUI owner changes.
 let returnToCanvas=orderedTimeField();
 const proxyFocused=restoreFocus&&document.activeElement===element;
 if(proxyFocused&&!returnToCanvas)for(let i=0;i<wasm.gallery_semantic_count();i++){
  if(wasm.gallery_semantic(i,7)){returnToCanvas=true;break;}
 }
 const mirror=semanticNodes.get(element.dataset.cuiSemanticId);
 secureInput.reset();composing=false;
 if(mirror)mirror.removeAttribute('aria-hidden');
 if(proxyFocused&&returnToCanvas)canvas.focus({preventScroll:true});
}
function syncTextTarget(config=galleryTextTargetConfig()){
 if(!config||(document.activeElement!==canvas&&document.activeElement!==secureInput.element)){
  releaseTextTarget();
  return;
 }
 const index=semanticIndex(config.id),mirror=semanticNodes.get(`cui-semantic-${config.id}`);
 const role=mirror?.getAttribute('role');
 const presentation=orderedTimeField()&&index>=0?{
  anchor:canvas,decorate:orderedImeSemantics(index),
  replaceValue:wasm.gallery_semantic(index,45)?orderedValueRequest(index):undefined
 }:
  role==='textbox'||role==='combobox'?textboxTargetSemantics(index,mirror,config):{};
 const rect=canvas.getBoundingClientRect();
 const [x,y,h]=config.readonly?[1,2,4].map(f=>wasm.gallery_semantic(index,f)):
  [0,1,3].map(f=>wasm.gallery_ime_rect(f));
 secureInput.sync({...config,label:'Canvas text input',...presentation},
  {x:rect.left+Math.max(0,x),y:rect.top+Math.max(0,y),h});
 const imeTarget=secureInput.element;
 if(mirror&&imeTarget?.dataset.cuiSemanticId===mirror.id)setSemanticIdRef(mirror,'aria-hidden','true');
 if(imeTarget&&!boundImeTargets.has(imeTarget)){
  boundImeTargets.add(imeTarget);imeTarget.tabIndex=-1;imeTarget.style.pointerEvents='none';
  imeTarget.addEventListener('keyup',event=>{
   if(secureInput.element===imeTarget)handleCanvasKey(event,4);
  });
 }
}
const keys={Tab:1,Enter:2,' ':3,Escape:4,ArrowLeft:5,ArrowRight:6,ArrowUp:7,ArrowDown:8,Home:9,End:10,Backspace:11,Delete:12,PageUp:19,PageDown:20,F10:53,ContextMenu:54};
function keyIdentity(key){return keys[key]||(key.length===1?wasm.gallery_key_identity(key.charCodeAt(0)):0);}
function plainCharacterInput(e){return e.key.length===1&&!e.ctrlKey&&!e.metaKey&&!e.altKey&&!e.isComposing;}
function focusedGalleryTextbox(){
 const count=wasm.gallery_semantic_count();
 for(let i=0;i<count;i++)if(wasm.gallery_semantic(i,0)===6&&wasm.gallery_semantic(i,7))return true;
 return false;
}
function prefersCharacterInput(e){return plainCharacterInput(e)&&focusedGalleryTextbox();}
function mods(e){return(e.shiftKey?1:0)|(e.ctrlKey?2:0)|(e.altKey?4:0)|(e.metaKey?8:0);}
const pointerButton=e=>e.button===2?1:e.button===1?2:0;
let suppressCompatibilityMouse=false;
const pageTouches=new Map();
function applyTouchPageFallback(){
 for(const [id,t] of pageTouches){
  const dx=t.x-t.originX,dy=t.y-t.originY;
  if(!t.owned&&!t.blocked&&pageTouches.size===1&&Math.abs(dy)>=8&&Math.abs(dy)>Math.abs(dx)&&wasm.gallery_touch_page_available(id)){
   t.owned=true;wasm.gallery_touch(7,0,0,id,1);requestFrame();
   window.scrollBy(0,-(t.y-t.ackY));
  }
  t.ackY=t.y;
 }
}

let hoverPointerCapture=null,pointerFocusSuspended=false;
function pointerFocusLoss(){
 hoverPointerCapture=null;plotMouseDrag=false;
 if(!pointerFocusSuspended){wasm?.gallery_event(7,0,0,0,0,0,0,0);pointerFocusSuspended=true;}
 pointerPresenceLeave();
}
canvas.addEventListener('focus',()=>{pointerFocusSuspended=false;});
window.addEventListener('focus',()=>{pointerFocusSuspended=false;});
function pointerPresenceLeave(){wasm?.gallery_event(15,0,0,0,0,0,0,0);requestFrame();}
function pointerOutsideCanvas(e,rect){return e.clientX<rect.left||e.clientY<rect.top||e.clientX>=rect.right||e.clientY>=rect.bottom;}
canvas.addEventListener('pointerenter',e=>{
 if(!wasm||e.pointerType==='touch')return;pointerFocusSuspended=false;const rect=canvas.getBoundingClientRect();
 wasm.gallery_event(14,0,0,0,0,0,0,0);
 wasm.gallery_event(0,e.clientX-rect.left,e.clientY-rect.top,0,mods(e),0,0,0);requestFrame();
});
for(const [event,type] of [['pointermove',0],['pointerdown',1],['pointerup',2]])canvas.addEventListener(event,e=>{
 if(!wasm)return;
 const rect=canvas.getBoundingClientRect();
 if(e.pointerType==='touch'){
  if(type===1){
   if(pageTouches.size>=16){for(const t of pageTouches.values())t.blocked=true;}
   else {const blocked=pageTouches.size!==0;for(const t of pageTouches.values())t.blocked=true;
    const hostOnly=Array.from(pageTouches.values()).some(t=>t.owned);
    pageTouches.set(e.pointerId,{originX:e.clientX,originY:e.clientY,x:e.clientX,y:e.clientY,ackY:e.clientY,owned:hostOnly,blocked});
    if(hostOnly){canvas.setPointerCapture(e.pointerId);suppressCompatibilityMouse=true;requestFrame();return;}
   }
  }else {const t=pageTouches.get(e.pointerId);if(t){
   if(t.owned){if(type===0&&!t.blocked&&pageTouches.size===1)window.scrollBy(0,t.y-e.clientY);
    t.x=e.clientX;t.y=e.clientY;if(type===2)pageTouches.delete(e.pointerId);requestFrame();return;}
   t.x=e.clientX;t.y=e.clientY;if(type===2)pageTouches.delete(e.pointerId);
  }}
 }
 if(type===1){pointerFocusSuspended=false;if(e.pointerType!=='touch')hoverPointerCapture=e.pointerId;canvas.focus({preventScroll:true});canvas.setPointerCapture(e.pointerId);suppressCompatibilityMouse=e.pointerType!=='mouse';}
 if(type===2&&hoverPointerCapture===e.pointerId)hoverPointerCapture=null;
 if(type!==0&&e.pointerType==='mouse')return; // MouseEvent.detail carries the click count; PointerEvent.detail is zero.
 if(e.pointerType==='touch'||e.pointerType==='pen')wasm.gallery_touch(type,e.clientX-rect.left,e.clientY-rect.top,e.pointerId,e.pointerType==='touch'?1:2);
 else wasm.gallery_event(type,e.clientX-rect.left,e.clientY-rect.top,0,mods(e),0,pointerButton(e),type===0?0:1);
 if(e.pointerType!=='touch'&&pointerOutsideCanvas(e,rect))pointerPresenceLeave();requestFrame();
});
for(const [event,type] of [['mousedown',1],['mouseup',2]])canvas.addEventListener(event,e=>{
 if(!wasm)return;
 // A touch tap may synthesize mouse events after the finalized text proxy has
 // taken focus. Suppress their browser default as well as duplicate CUI input:
 // the default mousedown would focus canvas again and clear the text owner.
 if(suppressCompatibilityMouse){e.preventDefault();return;}
 const rect=canvas.getBoundingClientRect();
 wasm.gallery_event(type,e.clientX-rect.left,e.clientY-rect.top,0,mods(e),0,pointerButton(e),Math.max(1,e.detail));
 if(pointerOutsideCanvas(e,rect))pointerPresenceLeave();requestFrame();
});
let plotMouseDrag=false;
function plotViewportActive(){return selected?.name==='Plot'&&Number($('plot-mode').value)<7;}
canvas.addEventListener('mousedown',e=>{if(plotViewportActive()&&e.button===0&&e.shiftKey)plotMouseDrag=true;});
canvas.addEventListener('pointerup',e=>{if(e.pointerType==='mouse')plotMouseDrag=false;});
canvas.addEventListener('mouseup',()=>{plotMouseDrag=false;});
function cancelPlotMouse(e){if(e.pointerType!=='touch'&&(plotMouseDrag||hoverPointerCapture===e.pointerId)){plotMouseDrag=false;hoverPointerCapture=null;wasm?.gallery_event(7,0,0,0,0,0,0,0);requestFrame();}}
canvas.addEventListener('lostpointercapture',cancelPlotMouse);
canvas.addEventListener('pointercancel',cancelPlotMouse);
canvas.addEventListener('wheel',e=>{
 if(!wasm)return;const rect=canvas.getBoundingClientRect(),x=e.clientX-rect.left,y=e.clientY-rect.top;
 const scale=e.deltaMode===1?32:e.deltaMode===2?canvas.clientHeight:1;
 if(plotViewportActive()&&e.ctrlKey&&!$('disabled').checked&&!wasm.gallery_modal()){
  const plot=Array.from({length:wasm.gallery_semantic_count()},(_,i)=>i).find(i=>wasm.gallery_semantic(i,0)===20&&!wasm.gallery_semantic(i,5)&&x>=wasm.gallery_semantic(i,1)&&y>=wasm.gallery_semantic(i,2)&&x<wasm.gallery_semantic(i,1)+wasm.gallery_semantic(i,3)&&y<wasm.gallery_semantic(i,2)+wasm.gallery_semantic(i,4));
  if(plot!==undefined){e.preventDefault();wasm.gallery_plot_wheel(x,y,e.deltaY*scale);requestFrame();return;}
 }

 let dx=e.deltaX*scale,dy=e.deltaY*scale;
 if(e.shiftKey&&dx===0){dx=dy;dy=0;}
 const consumes=Array.from({length:wasm.gallery_semantic_count()},(_,i)=>i).some(i=>{const f=n=>wasm.gallery_semantic(i,n);if(!f(17)||f(5)||x<f(1)||y<f(2)||x>=f(1)+f(3)||y>=f(2)+f(4))return false;return(dx>0&&f(18)<f(20))||(dx<0&&f(18)>0)||(dy>0&&f(19)<f(21))||(dy<0&&f(19)>0);});
 if(consumes){e.preventDefault();if(selected.example||['Scrollable','Sidebar','VirtualList','DataTable','Tabs'].includes(selected.name))wasm.gallery_scroll_pixels(x,y,-dx,-dy);else wasm.gallery_scroll(x,y,-dx/32,-dy/32);requestFrame();}
},{passive:false});
canvas.addEventListener('pointerleave',e=>{if(e.pointerType!=='touch')pointerPresenceLeave();});
canvas.addEventListener('contextmenu',e=>e.preventDefault());
canvas.addEventListener('click',()=>{suppressCompatibilityMouse=false;});
canvas.parentElement.addEventListener('scroll',()=>{
 if(secureInput.element)syncTextTarget();
},{passive:true});
function cancelPageTouches(){for(const [id,t] of pageTouches)if(!t.owned)wasm?.gallery_touch(7,0,0,id,1);pageTouches.clear();requestFrame();}
window.addEventListener('blur',()=>{cancelPageTouches();pointerFocusLoss();secureInput.reset();composing=false;wasm?.gallery_focus(0xffffffff);requestFrame();});window.addEventListener('hashchange',cancelPageTouches);
canvas.addEventListener('lostpointercapture',e=>{const t=pageTouches.get(e.pointerId);if(!t)return;pageTouches.delete(e.pointerId);if(!t.owned)wasm?.gallery_touch(7,0,0,e.pointerId,1);requestFrame();});
canvas.addEventListener('pointercancel',e=>{const t=pageTouches.get(e.pointerId);pageTouches.delete(e.pointerId);if(!t?.owned)wasm?.gallery_touch(7,0,0,e.pointerId,e.pointerType==='touch'?1:2);requestFrame();});
canvas.addEventListener('blur',e=>{if(secureInput.element&&e.relatedTarget===secureInput.element)return;pointerFocusLoss();wasm?.gallery_focus(0xffffffff);requestFrame();});
function handleCanvasKey(e,type){
 if(!wasm||deferClipboardKey(e,type))return;
 if((e.key==='F10'||e.key==='ContextMenu')&&(selected.name!=='Tree'||e.ctrlKey||e.altKey||e.metaKey||
     (e.key==='F10'?!e.shiftKey:e.shiftKey)))return;
 const key=keyIdentity(e.key);
 if(e.key==='Tab'&&orderedTimeField()){
  if(type!==3||e.ctrlKey||e.metaKey||e.altKey||composing||e.isComposing)return;
  if(e.repeat){e.preventDefault();return;}
  if(!wasm.gallery_ordered_time_tab(Number(e.shiftKey)))return;
  // Use the real queued edits and traversal before the browser runs its Tab default.
  try {
   render();
   if(!wasm.gallery_ordered_time_leave())e.preventDefault();
  }catch(error){e.preventDefault();fatal(error);}
  return;
 }
 if(e.key==='Tab'&&!composing&&!e.isComposing){
  const enabled=Array.from({length:wasm.gallery_semantic_count()},(_,i)=>i).filter(i=>!wasm.gallery_semantic(i,5)&&!wasm.gallery_semantic(i,37)&&(wasm.gallery_semantic(i,36)||wasm.gallery_semantic(i,9)>=0)&&(interactiveRoles.includes(wasm.gallery_semantic(i,0))||wasm.gallery_semantic(i,33))).sort((a,b)=>wasm.gallery_tab_compare(a,b));
  const focused=enabled.findIndex(i=>wasm.gallery_semantic(i,7));
  const focusedHandlesTab=focused>=0&&wasm.gallery_semantic(enabled[focused],35);
  if(!focusedHandlesTab&&!wasm.gallery_modal()&&!wasm.gallery_keyboard_trapped()&&(!enabled.length||(e.shiftKey&&focused===0)||(!e.shiftKey&&focused===enabled.length-1&&focused>=0)))return;
 }
 if(key){if(!composing&&!e.isComposing)e.preventDefault();wasm.gallery_keyboard_event(type,key,mods(e),Number(e.repeat),Number(e.isComposing||composing),Number(prefersCharacterInput(e)));}
 if(type===3 && !e.target.readOnly && e.key.length===1 && !composing && !e.isComposing && !e.ctrlKey&&!e.metaKey&&!e.altKey && (prefersCharacterInput(e)||selected.name==='Input'||selected.name==='Form'||selected.name==='Input Group'||selected.name==='OtpInput'||selected.name==='Editor'||selected.name==='NumberInput'||selected.name==='Combobox'||selected.name==='TimeField'||selected.name==='Toolbar'||selected.name==='Textarea'||selected.name==='Settings'||selected.name==='Command'||selected.name==='Questionnaire'||['Tree','List','Select','Menu','ContextMenu','DropdownButton'].includes(selected.name))){
  e.preventDefault();const bytes=encoder.encode(e.key),pointer=wasm.malloc(bytes.length);new Uint8Array(wasm.memory.buffer,pointer,bytes.length).set(bytes);wasm.gallery_text(pointer,bytes.length);wasm.free(pointer);
 }requestFrame();
}
for(const [event,type] of [['keydown',3],['keyup',4]])canvas.addEventListener(event,e=>handleCanvasKey(e,type));
// An animation tick can paint the new preference before its change event arrives.
// Coalesce that late notification; other input and pending frames retain their own scheduling.
reducedMotion.addEventListener('change',()=>{if(window.cuiGallery?.renderedReducedMotion!==reducedMotion.matches)requestFrame();});
systemDark.addEventListener('change',()=>{if(themeChoice==='system')syncTheme();});
$('search').addEventListener('input',()=>{$('docs-page').hidden?navigation():docsNavigation();});window.addEventListener('hashchange',route);window.addEventListener('popstate',route);
window.addEventListener('keydown',event=>{
 const editing=event.target instanceof HTMLElement&&(event.target.matches('input,textarea,select')||event.target.isContentEditable||event.target.closest('[role="textbox"]'))||(event.target===canvas&&wasm&&prefersCharacterInput(event));
 if(event.key==='/'&&!editing&&!event.ctrlKey&&!event.metaKey&&!event.altKey){event.preventDefault();document.body.classList.add('menu-open');$('search').focus();$('search').select();}
 if(event.key==='Enter'&&document.activeElement===$('search')){const first=($('docs-page').hidden?$('catalog'):$('docs-nav')).querySelector('a');if(first){event.preventDefault();location.hash=first.getAttribute('href');$('search').value='';$('docs-page').hidden?navigation():docsNavigation();$('search').blur();}}
 if(event.key==='Escape'&&document.activeElement===$('search')){$('search').value='';$('docs-page').hidden?navigation():docsNavigation();$('search').blur();}
});
async function copyCode(button,code){
 const original=button.textContent;
 try{await navigator.clipboard.writeText(code);button.textContent='Copied';}
 catch{button.textContent='Copy unavailable';}
 setTimeout(()=>button.textContent=original,1800);
}
$('copy-install').addEventListener('click',()=>copyCode($('copy-install'),$('install-code').textContent));
$('choice-typography').addEventListener('change',requestFrame);
$('copy-quickstart').addEventListener('click',()=>copyCode($('copy-quickstart'),$('quickstart-code').textContent));
for(const control of [textPaintControl,textAlignmentControl,textWrapControl,textLineHeightControl,textTrackingControl])
 control.addEventListener('change',requestFrame);
$('copy-snippet').addEventListener('click',()=>copyCode($('copy-snippet'),$('snippet').textContent));
$('theme').addEventListener('change',()=>{const mode=$('theme').value;themeChoice=mode==='3'?'system':mode==='2'?'high-contrast':mode==='1'?darkDefault:lightDefault;syncTheme();});
$('palette-trigger').addEventListener('click',()=>$('palette-menu').hidden?openPalette():closePalette(true));
$('palette-menu').addEventListener('keydown',event=>{
 const options=[...$('palette-menu').querySelectorAll('[role="option"]')];const index=options.indexOf(document.activeElement);
 if(event.key==='Escape'){event.preventDefault();closePalette(true);return;}
 if(event.key==='ArrowDown'||event.key==='ArrowUp'||event.key==='Home'||event.key==='End'){
  event.preventDefault();const next=event.key==='Home'?0:event.key==='End'?options.length-1:(index+(event.key==='ArrowDown'?1:-1)+options.length)%options.length;
  options.forEach(option=>option.tabIndex=-1);options[next].tabIndex=0;options[next].focus();return;
 }
 if(event.key==='Tab')closePalette();
});
document.addEventListener('pointerdown',event=>{if(!event.target.closest('.palette-picker'))closePalette();});
for(const id of ['image-state','image-fit','image-grayscale','image-opacity','attachment-status','attachment-vertical','attachment-composed','carousel-visible'])$(id).addEventListener('change',requestFrame);
for(const id of ['description-columns','description-size','description-vertical','description-plain','status-right','status-custom','chrome-typography','dock-title-mode','resizable-nested','resizable-vertical','resizable-disabled','icon-choice','icon-size','icon-rotate','icon-color'])$(id).addEventListener('change',requestFrame);
for(const id of ['toolbar-size','toolbar-grouped','toolbar-input','toolbar-serif'])$(id).addEventListener('change',requestFrame);
for(const id of ['title-decoration','title-close','title-fullscreen'])$(id).addEventListener('change',requestFrame);
for(const id of ['motion-duration','motion-stagger','motion-easing','questionnaire-size','questionnaire-shortcuts','questionnaire-numbers','questionnaire-custom','speech-size','speech-unavailable','chart-kind','chart-curve','chart-dots','chart-labels','chart-value-axis','chart-large-axis','chart-series-legend','chart-animate','chart-custom-rows','chart-tooltip-appearance','text-view-format','text-view-scroll','text-view-fade','text-view-reading-type','settings-size','settings-variant','carousel-axis','carousel-loop','command-modal','command-loading','command-filterable','command-details','command-large-text','command-surface-style','sidebar-mode','sidebar-side','sidebar-collapsed','sidebar-large-text','textarea-rows','textarea-grow','textarea-readonly','textarea-nowrap'])$(id).addEventListener('change',requestFrame);
for(const id of ['button-collection','control-size','choice-required','choice-invalid','choice-skip-tab','radio-mode','radio-accept','radio-tab-order','radio-styled-cards','switch-side','switch-color','toggle-variant','toggle-segmented','toggle-selection'])$(id).addEventListener('change',requestFrame);
for(const id of ['design-size','design-radius','design-spacing'])$(id).addEventListener('change',requestFrame);
$('checkbox-state').addEventListener('change',()=>{wasm.gallery_checkbox_state(Number($('checkbox-state').value));requestFrame();});
$('list-bounded').addEventListener('change',requestFrame);
$('selection-mode').addEventListener('change',requestFrame);
$('menu-kind').addEventListener('change',requestFrame);
$('input-mode').addEventListener('change',requestFrame);
for(const id of ['time-field-tab-mode','pagination-mode','pagination-visible-pages','pagination-language','rating-shape','rating-half','rating-preview'])$(id).addEventListener('change',requestFrame);
for(const id of ['avatar-source','avatar-palette','avatar-hue','avatar-placeholder','avatar-rem','message-alignment','message-variant','message-inset','message-avatar','message-scrollbar','message-large-type','dropdown-names','dropdown-order','dropdown-skip','dropdown-toggle','dropdown-paint','dropdown-shadow','dropdown-variant','dropdown-size','dropdown-halves','dropdown-action','dropdown-anchor','dropdown-outline','dropdown-selected','tabs-mode','tabs-size','tabs-variant','tabs-manual','tabs-reorder','tabs-typography','progress-shape','progress-mode','shimmer-mode','disclosure-mode','disclosure-multiple','notification-anchor','notification-kind','notification-autohide','notification-typography','tag-variant','tag-color','tag-outline','tag-pill','marker-variant','marker-loading','marker-alignment','marker-icon'])$(id).addEventListener('change',requestFrame);
$('otp-groups').addEventListener('change',requestFrame);
$('otp-mask').addEventListener('change',requestFrame);
$('group-mode').addEventListener('change',requestFrame);
$('form-mode').addEventListener('change',requestFrame);
$('table-pin').addEventListener('change',requestFrame);
 $('table-mode').addEventListener('change',requestFrame);
 $('table-selection').addEventListener('change',requestFrame);
 $('table-custom-header').addEventListener('change',requestFrame);
 $('table-merged-cells').addEventListener('change',requestFrame);
 $('table-cell-styles').addEventListener('change',requestFrame);
 $('table-striped').addEventListener('change',requestFrame);
$('surface-variant').addEventListener('change',requestFrame);
$('date-locale').addEventListener('change',requestFrame);$('density').addEventListener('change',requestFrame);
$('date-typography').addEventListener('change',requestFrame);
$('date-display-pattern').addEventListener('change',requestFrame);
$('disabled').addEventListener('change',()=>{cancelScreenColor();requestFrame();});$('menu').onclick=()=>{const open=document.body.classList.toggle('menu-open');if(open&&document.body.classList.contains('home-route')&&innerWidth>700)$('search').focus();};new ResizeObserver(requestFrame).observe(canvas);
window.addEventListener('resize',()=>{if(selected?.name==='DatePicker')requestFrame();});
async function installShapedFonts(signal){
 if(typeof OffscreenCanvas!=='function')throw Error('Shaped text requires OffscreenCanvas');
 const fonts=await Promise.all(['regular','mono','arabic','italic','mono-italic'].map(async (name,index)=>{
  const path=`assets/fonts/shaped-${name}.ttf`;
  if(index>=3&&!shapedItalicAssets.includes(path))return null;
  const response=await fetch(galleryAsset(path),{signal});
  if(!response.ok)throw Error(`Cannot load the ${name} gallery font`);
  const bytes=await response.arrayBuffer();
  if(!bytes.byteLength||bytes.byteLength>4*1024*1024)throw Error(`Invalid ${name} gallery font size`);
  return bytes;
 }));
 const pointers=[];
 try{
  for(const bytes of fonts){
   if(!bytes){pointers.push(0);continue;}
   const pointer=wasm.malloc(bytes.byteLength);
   if(!pointer)throw Error('Cannot allocate gallery font storage');
   pointers.push(pointer);
   new Uint8Array(wasm.memory.buffer,pointer,bytes.byteLength).set(new Uint8Array(bytes));
  }
  if(!wasm.gallery_install_fonts(...fonts.flatMap((font,i)=>[pointers[i],font?.byteLength??0])))
   throw Error('Cannot initialize gallery shaping fonts');
 }catch(error){
  for(const pointer of pointers)wasm.free(pointer);
  throw error;
 }
 return createShapedTextRenderer(wasm);
}
async function initializeGallery(moduleResponse,requiresShaping=false,signal){
 const response=await moduleResponse;
 if(!response.ok)throw Error('Cannot fetch WebAssembly module');
 const imports={wasi_snapshot_preview1:wasiImports(),host:{measure:(ptr,len,size)=>{setCanvasFont(ctx,size);return ctx.measureText(stringAt(ptr,len)).width;},measure_styled:(ptr,len,size,weight,italic,monospace,familyId)=>{setCanvasFont(ctx,size,weight,!!italic,!!monospace,familyId>>>0);return ctx.measureText(stringAt(ptr,len)).width;},font_metrics:(size,weight,italic,monospace,familyId,pointer)=>{const metrics=canvasFontMetrics(size,weight,!!italic,!!monospace,familyId>>>0);if(!metrics)return 0;new Float32Array(wasm.memory.buffer,pointer,3).set(metrics);return 1;},clipboard_text:clipboardText,clipboard_write:clipboardWrite,clipboard_start:startClipboardWrite}};
 const module=await WebAssembly.compile(await response.arrayBuffer());
 const instance=await WebAssembly.instantiate(module,imports);
 wasm=instance.exports;
 wasm._initialize();
 if(requiresShaping&&!wasm.gallery_install_fonts)throw Error('Shaped text module is missing its font provider');
 const renderer=wasm.gallery_install_fonts?await installShapedFonts(signal):null;
 if(!wasm.gallery_init())throw Error('CUI initialization failed');
 shapedTextRenderer=renderer;
 shapedFonts=Boolean(renderer);
 if(shapedFonts)textFamilyControl.replaceChildren(new Option('Regular face','0'),new Option('Monospace face','3'));
 shadowRenderer=createCuiShadowRenderer(cuiShadowWasmRasterizer(wasm));
}
async function loadGallery(){
 if(shapedTextRequested){
  try{
   if(typeof OffscreenCanvas!=='function')throw Error('Shaped text requires OffscreenCanvas');
   const signal=AbortSignal.timeout(20000);
   await initializeGallery(fetch(galleryAsset('gallery-shaped.wasm'),{signal}),true,signal);
   return;
  }catch{
   wasm=null;
   shapedTextFailed=true;
  }
 }
 await initializeGallery(fetch(galleryAsset('gallery.wasm')));
}
try{
 const [,data,docs,presets]=await Promise.all([loadGallery(),fetch(galleryAsset('catalog.json'),{cache:'no-cache'}).then(r=>r.json()),fetch(galleryAsset('docs.json'),{cache:'no-cache'}).then(r=>{if(!r.ok)throw Error('Cannot fetch documentation');return r.json();}),fetch(galleryAsset('themes.json'),{cache:'no-cache'}).then(r=>{if(!r.ok)throw Error('Cannot fetch themes');return r.json();})]);catalog=data;documents=docs;themes=presets;
 let saved;try{saved=localStorage.getItem('cui.theme');}catch{}themeChoice=saved==='system'||saved==='high-contrast'||themes.some(theme=>theme.id===saved)?saved:'system';buildPaletteMenu();syncTheme();
 const regexOption=$('input-mode').querySelector('option[value="9"]');regexOption.disabled=!wasm.gallery_regex_available();regexOption.textContent=regexOption.disabled?'Unicode letters · regex (unavailable)':'Unicode letters · regex';
 window.cuiGallery={exports:wasm,stories,catalog,documents,themes,video:videoHost,render,shadowStats:()=>shadowRenderer.stats(),get themeChoice(){return themeChoice;}};$('home-story-count').textContent=String(Object.keys(stories).length);route();
}catch(error){fatal(error);}

for(const id of ['text-family','text-italic'])$(id).addEventListener('change',syncShapedTypography);
for(const id of ['effect-angle','effect-blur','effect-opacity','text-family','text-size','text-weight','text-italic'])$(id).addEventListener('change',requestFrame);

$('plot-mode').addEventListener('change',()=>{
 const viewport=plotViewportActive();
 $('plot-pan-axes').hidden=!viewport;
 $('plot-large-axis-control').hidden=!viewport||$('plot-mode').value==='3';
 $('disabled').parentElement.hidden=!viewport;
 $('density').hidden=!viewport;
 $('snippet').textContent=viewport?snippets.Plot:plotWeeklyExample;
 requestFrame();
});
$('plot-pan-axes').addEventListener('change',requestFrame);
$('plot-large-axis').addEventListener('change',requestFrame);
$('virtual-axis').addEventListener('change',requestFrame);

for(const id of ['scrollbar-policy','scrollbar-width','scrollbar-radius','scrollbar-track'])$(id).addEventListener('change',requestFrame);

function paginationCustomHeight(){
 const control=$('pagination-height');
 const height=Number(control.value)||Number(control.defaultValue);
 return Math.min(Number(control.max),Math.max(Number(control.min),Math.round(height*2)/2));
}
$('pagination-custom').addEventListener('change',requestFrame);
$('pagination-height').addEventListener('input',requestFrame);
$('pagination-height').addEventListener('change',()=>{
 $('pagination-height').value=String(paginationCustomHeight());
 requestFrame();
});
$('settings-example').addEventListener('change',requestFrame);
$('settings-reveal-workspace').addEventListener('click',()=>{settingsRevealWorkspace=true;requestFrame();});
