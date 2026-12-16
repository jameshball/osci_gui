/*
  ==============================================================================

   This file is part of the osci-render GUI module
   Copyright (c) 2026 James H Ball

  ==============================================================================
*/

#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "osci_gui_config.h"

/*******************************************************************************
 The block below describes the properties of this module, and is read by
 the Projucer to automatically generate project code that uses it.

 BEGIN_JUCE_MODULE_DECLARATION

  ID:                osci_gui
  vendor:            jameshball
  version:           1.0.0
  name:              osci GUI
  description:       Shared JUCE GUI components and styling for osci apps
  website:           https://osci-render.com
  license:           GPLv3
  minimumCppStandard: 20

 dependencies:      juce_core, juce_graphics, juce_gui_basics, juce_gui_extra, juce_audio_processors, juce_audio_utils, juce_animation, melatonin_blur

 END_JUCE_MODULE_DECLARATION

*******************************************************************************/

#include <juce_animation/juce_animation.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <melatonin_blur/melatonin_blur.h>
#if OSCI_GUI_ENABLE_OSCI_PARAMETERS || OSCI_GUI_ENABLE_VISUALISER
#include <osci_render_core/osci_render_core.h>
#endif

#include "lookandfeel/osci_LookAndFeel.h"
#include "lookandfeel/osci_OverlayLookAndFeel.h"
#include "components/osci_ContextMenuLabel.h"
#if OSCI_GUI_ENABLE_OSCI_PARAMETERS
#include "components/osci_ParameterContextMenu.h"
#include "components/osci_BooleanParamCCHelper.h"
#endif
#include "components/osci_ToggleAnimationController.h"
#include "components/osci_HoverAnimationMixin.h"
#include "components/osci_AnimatedTextButton.h"
#include "components/osci_OverlayListBox.h"
#include "components/osci_TextEditor.h"
#include "components/osci_SvgButton.h"
#include "components/osci_LinkIcons.h"
#include "components/osci_CloseButton.h"
#include "components/osci_NotificationComponent.h"
#include "components/osci_CallOut.h"
#include "components/osci_ShortcutKey.h"
#include "components/osci_WithPopupMenu.h"
#include "components/osci_UndoHistory.h"
#include "components/osci_UndoRedoComponent.h"
#include "components/osci_Reveal.h"
#include "components/osci_SwitchButton.h"
#if OSCI_GUI_ENABLE_OSCI_PARAMETERS
#include "components/osci_SvgSwitchButton.h"
#endif
#include "components/osci_DebouncedCallback.h"
#include "components/osci_SliderTextBox.h"
#include "components/osci_LabelledTextBox.h"
#include "components/osci_ValuePopupHelper.h"
#include "components/osci_VerticalTabListComponent.h"
#include "components/osci_PanelHeader.h"
#include "components/osci_TabBar.h"
#include "components/osci_ParameterSyncHelper.h"
#include "components/osci_DownloadProgressComponent.h"
#include "components/osci_DownloaderComponent.h"
#include "components/osci_StopwatchComponent.h"
#if OSCI_GUI_ENABLE_OSCI_PARAMETERS
#include "components/osci_VolumeComponent.h"
#endif
#include "components/osci_CustomTooltipWindow.h"
#include "components/osci_ScrollFadeOverlay.h"
#include "components/osci_ScrollFadeViewport.h"
#include "components/osci_ListBoxScrollFades.h"
#include "components/osci_ClickAwayUnfocuser.h"
#include "components/osci_OverlayComponent.h"
#include "components/osci_CardComponent.h"
#include "components/osci_MetricCardComponent.h"
#include "components/osci_ColourSwatchComponent.h"
#include "components/osci_ErrorOverlay.h"
#include "components/osci_NumberedStepsComponent.h"
#include "components/osci_LicenseHelpOverlay.h"
#include "components/osci_GridItemComponent.h"
#include "components/osci_GridComponent.h"
#include "components/osci_PanelDivider.h"
#include "components/osci_SectionStack.h"
#include "components/osci_ColourPicker.h"
#include "components/osci_LineBatch.h"
#include "components/osci_DisabledOverlay.h"
#include "components/list/osci_VListBox.h"
#include "components/list/osci_ComponentList.h"
#include "components/list/osci_DraggableListBox.h"
#include "components/midi/osci_CustomMidiKeyboardComponent.h"
#if OSCI_GUI_ENABLE_VISUALISER
#include "visualiser/osci_OpenGLTexture.h"
#include "visualiser/osci_OpenGLFrameMirror.h"
#include "visualiser/osci_OpenGLTextureView.h"
#endif
#include "components/parameters/osci_DarkBarPainter.h"
#include "components/parameters/osci_LabelledBarComponent.h"
#include "components/parameters/osci_InlineEditorHelper.h"
#include "components/parameters/osci_InlineValueEditor.h"
#include "components/parameters/osci_DoubleTextBox.h"
#if OSCI_GUI_ENABLE_OSCI_PARAMETERS
#include "components/parameters/osci_ParameterBarComponent.h"
#include "components/parameters/osci_ToggleLabelComponent.h"
#endif
#include "components/sliders/osci_RotaryKnobComponent.h"
#include "components/sliders/osci_PhaseSliderComponent.h"
