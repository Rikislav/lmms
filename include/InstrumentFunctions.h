/*
 * InstrumentFunctions.h - models for instrument-functions-tab
 *
 * Copyright (c) 2004-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
 *
 * This file is part of LMMS - https://lmms.io
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program (see COPYING); if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 *
 */

#ifndef LMMS_INSTRUMENT_FUNCTIONS_H
#define LMMS_INSTRUMENT_FUNCTIONS_H

#include <atomic>

#include "AutomatableModel.h"
#include "ComboBoxModel.h"
#include "JournallingObject.h"
#include "TempoSyncKnobModel.h"

namespace lmms
{

class InstrumentTrack;  // IWYU pragma: keep
class NotePlayHandle;

namespace gui
{

class InstrumentFunctionNoteStackingView;
class InstrumentFunctionArpeggioView;

}


class InstrumentFunctionNoteStacking : public Model, public JournallingObject
{
	Q_OBJECT

public:
	InstrumentFunctionNoteStacking( Model * _parent );
	~InstrumentFunctionNoteStacking() override = default;

	void processNote( NotePlayHandle* n );

	//! While \p index is not -1, that chord is played instead of the selected one, also if
	//! stacking is switched off. Used by the chord editor to let the user hear a chord.
	void setPreviewChord(int index) { m_previewChord = index; }
	bool isEnabled() const { return m_previewChord >= 0 || m_chordsEnabledModel.value(); }


	void saveSettings( QDomDocument & _doc, QDomElement & _parent ) override;
	void loadSettings( const QDomElement & _this ) override;

	inline QString nodeName() const override
	{
		return "chordcreator";
	}


private slots:
	void updateChords(int removedChord = -1);

private:
	int chordIndex() const { const int preview = m_previewChord; return preview >= 0 ? preview : m_chordsModel.value(); }

	BoolModel m_chordsEnabledModel;
	ComboBoxModel m_chordsModel;
	FloatModel m_chordRangeModel;
	std::atomic<int> m_previewChord = -1;


	friend class gui::InstrumentFunctionNoteStackingView;

} ;




class InstrumentFunctionArpeggio : public Model, public JournallingObject
{
	Q_OBJECT
public:
	enum class ArpDirection
	{
		Up,
		Down,
		UpAndDown,
		DownAndUp,
		Random
	} ;

	InstrumentFunctionArpeggio( Model * _parent );
	~InstrumentFunctionArpeggio() override = default;

	void processNote( NotePlayHandle* n );

	//! See InstrumentFunctionNoteStacking::setPreviewChord()
	void setPreviewChord(int index) { m_previewChord = index; }
	//! While on, the arpeggio is switched off, so that the chord editor can play a plain chord
	void setPreviewOff(bool off) { m_previewOff = off; }
	bool isEnabled() const { return !m_previewOff && (m_previewChord >= 0 || m_arpEnabledModel.value()); }


	void saveSettings( QDomDocument & _doc, QDomElement & _parent ) override;
	void loadSettings( const QDomElement & _this ) override;

	inline QString nodeName() const override
	{
		return "arpeggiator";
	}


private slots:
	void updateChords(int removedChord = -1);

private:
	enum class ArpMode
	{
		Free,
		Sort,
		Sync
	} ;

	int chordIndex() const { const int preview = m_previewChord; return preview >= 0 ? preview : m_arpModel.value(); }

	BoolModel m_arpEnabledModel;
	ComboBoxModel m_arpModel;
	std::atomic<int> m_previewChord = -1;
	std::atomic<bool> m_previewOff = false;
	FloatModel m_arpRangeModel;
	FloatModel m_arpRepeatsModel;
	FloatModel m_arpCycleModel;
	FloatModel m_arpSkipModel;
	FloatModel m_arpMissModel;
	TempoSyncKnobModel m_arpTimeModel;
	FloatModel m_arpGateModel;
	ComboBoxModel m_arpDirectionModel;
	ComboBoxModel m_arpModeModel;


	friend class InstrumentTrack;
	friend class gui::InstrumentFunctionArpeggioView;

} ;


} // namespace lmms

#endif // LMMS_INSTRUMENT_FUNCTIONS_H
