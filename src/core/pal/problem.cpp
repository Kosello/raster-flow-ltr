// Raster Flow LTR: modified 2026-12-22 for the QGIS 3.44.17 performance fork.
/*
 *   libpal - Automated Placement of Labels Library
 *
 *   Copyright (C) 2008 Maxence Laurent, MIS-TIC, HEIG-VD
 *                      University of Applied Sciences, Western Switzerland
 *                      http://www.hes-so.ch
 *
 *   Contact:
 *      maxence.laurent <at> heig-vd <dot> ch
 *    or
 *      eric.taillard <at> heig-vd <dot> ch
 *
 * This file is part of libpal.
 *
 * libpal is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * libpal is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with libpal.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "pal.h"
#include "layer.h"
#include "feature.h"
#include "geomfunction.h"
#include "labelposition.h"
#include "problem.h"
#include "util.h"
#include "priorityqueue.h"
#include "internalexception.h"
#include "qgslabelingenginerule.h"
#include <cfloat>
#include <algorithm>
#include <limits> //for std::numeric_limits<int>::max()

#include "qgslabelingengine.h"

using namespace pal;

inline void delete_chain( Chain *chain )
{
  if ( chain )
  {
    delete[] chain->feat;
    delete[] chain->label;
    delete chain;
  }
}

Problem::Problem( const QgsRectangle &extent )
  : mAllCandidatesIndex( extent )
  , mActiveCandidatesIndex( extent )
{

}

void Problem::addCandidatePosition( std::unique_ptr<LabelPosition> position )
{
  mLabelPositions.emplace_back( std::move( position ) );
}

Problem::~Problem() = default;

void Problem::reduce()
{
  int k;

  int counter = 0;

  int lpid;

  std::vector<bool> ok( mTotalCandidates, false );

  LabelPosition *lp2 = nullptr;

  while ( true )
  {
    if ( pal->isCanceled() )
      break;

    bool finished = true;
    for ( std::size_t feature = 0; feature < mFeatureCount; feature++ )
    {
      if ( pal->isCanceled() )
        break;

      // for each candidate
      const int totalCandidatesForFeature = mCandidateCountForFeature[feature];
      for ( int candidateIndex = 0; candidateIndex < totalCandidatesForFeature; candidateIndex++ )
      {
        if ( !ok[mFirstCandidateIndexForFeature[feature] + candidateIndex] )
        {
          if ( mLabelPositions.at( mFirstCandidateIndexForFeature[feature] + candidateIndex )->getNumOverlaps() == 0 ) // if candidate has no overlap
          {
            finished = false;
            ok[mFirstCandidateIndexForFeature[feature] + candidateIndex] = true;
            // 1) remove worse candidates from candidates
            // 2) update nb_overlaps
            counter += totalCandidatesForFeature - candidateIndex - 1;

            for ( k = candidateIndex + 1; k < totalCandidatesForFeature; k++ )
            {

              lpid = mFirstCandidateIndexForFeature[feature] + k;
              ok[lpid] = true;
              lp2 = mLabelPositions[lpid ].get();

              mNbOverlap -= lp2->getNumOverlaps();

              const QgsRectangle searchBounds = lp2->boundingBoxForCandidateConflicts( pal );
              mAllCandidatesIndex.intersects( searchBounds, [&lp2, this]( const LabelPosition * lp ) -> bool
              {
                if ( candidatesAreConflicting( lp2, lp ) )
                {
                  const_cast< LabelPosition * >( lp )->decrementNumOverlaps();
                  lp2->decrementNumOverlaps();
                }

                return true;
              } );
              lp2->removeFromIndex( mAllCandidatesIndex, pal );
            }

            mCandidateCountForFeature[feature] = candidateIndex + 1;
            break;
          }
        }
      }
    }

    if ( finished )
      break;
  }

  this->mTotalCandidates -= counter;
}

void Problem::ignoreLabel( const LabelPosition *lp, PriorityQueue &list, PalRtree< LabelPosition > &candidatesIndex )
{
  if ( list.isIn( lp->getId() ) )
  {
    list.remove( lp->getId() );

    const QgsRectangle searchBounds = lp->boundingBoxForCandidateConflicts( pal );
    candidatesIndex.intersects( searchBounds, [lp, &list, this]( const LabelPosition * lp2 )->bool
    {
      if ( lp2->getId() != lp->getId() && list.isIn( lp2->getId() ) && candidatesAreConflicting( lp2, lp ) )
      {
        list.decreaseKey( lp2->getId() );
      }
      return true;
    } );
  }
}

/* Better initial solution
 * Step one FALP (Yamamoto, Camara, Lorena 2005)
 */
void Problem::init_sol_falp()
{
  int label;

  mSol.init( mFeatureCount );

  PriorityQueue list( mTotalCandidates, mAllNblp, true );

  LabelPosition *lp = nullptr;

  for ( int feature = 0; feature < static_cast< int >( mFeatureCount ); feature++ )
  {
    const int totalCandidatesForFeature = mCandidateCountForFeature[feature];
    for ( int candidateIndex = 0; candidateIndex < totalCandidatesForFeature; candidateIndex++ )
    {
      label = mFirstCandidateIndexForFeature[feature] + candidateIndex;
      try
      {
        list.insert( label, mLabelPositions.at( label )->getNumOverlaps() );
      }
      catch ( pal::InternalException::Full & )
      {
        continue;
      }
    }
  }

  while ( list.getSize() > 0 ) // O (log size)
  {
    if ( pal->isCanceled() )
    {
      return;
    }

    label = list.getBest();   // O (log size)

    lp = mLabelPositions[ label ].get();

    if ( lp->getId() != label )
    {
      //error
    }

    const int probFeatId = lp->getProblemFeatureId();
    mSol.activeLabelIds[probFeatId] = label;

    for ( int candidateIndex = mFirstCandidateIndexForFeature[probFeatId]; candidateIndex < mFirstCandidateIndexForFeature[probFeatId] + mCandidateCountForFeature[probFeatId]; candidateIndex++ )
    {
      ignoreLabel( mLabelPositions[ candidateIndex ].get(), list, mAllCandidatesIndex );
    }


    const QgsRectangle searchBounds = lp->boundingBoxForCandidateConflicts( pal );
    std::vector< const LabelPosition * > conflictingPositions;
    mAllCandidatesIndex.intersects( searchBounds, [lp, &conflictingPositions, this]( const LabelPosition * lp2 ) ->bool
    {
      if ( candidatesAreConflicting( lp, lp2 ) )
      {
        conflictingPositions.emplace_back( lp2 );
      }
      return true;
    } );

    for ( const LabelPosition *conflict : conflictingPositions )
    {
      ignoreLabel( conflict, list, mAllCandidatesIndex );
    }

    lp->insertIntoIndex( mActiveCandidatesIndex, pal );
  }

  if ( mDisplayAll )
  {
    LabelPosition *retainedLabel = nullptr;

    for ( std::size_t i = 0; i < mFeatureCount; i++ ) // forearch hidden feature
    {
      if ( mSol.activeLabelIds[i] == -1 )
      {
        int nbOverlap = std::numeric_limits<int>::max();
        const int firstCandidateIdForFeature = mFirstCandidateIndexForFeature[i];
        const int totalCandidatesForFeature = mCandidateCountForFeature[i];
        for ( int candidateIndexForFeature = 0; candidateIndexForFeature < totalCandidatesForFeature; candidateIndexForFeature++ )
        {
          lp = mLabelPositions[ firstCandidateIdForFeature + candidateIndexForFeature ].get();
          lp->resetNumOverlaps();

          const QgsRectangle searchBounds = lp->boundingBoxForCandidateConflicts( pal );
          mActiveCandidatesIndex.intersects( searchBounds, [&lp, this]( const LabelPosition * lp2 )->bool
          {
            if ( candidatesAreConflicting( lp, lp2 ) )
            {
              lp->incrementNumOverlaps();
            }
            return true;
          } );

          if ( lp->getNumOverlaps() < nbOverlap )
          {
            retainedLabel = lp;
            nbOverlap = lp->getNumOverlaps();
          }
        }
        mSol.activeLabelIds[i] = retainedLabel->getId();

        retainedLabel->insertIntoIndex( mActiveCandidatesIndex, pal );

      }
    }
  }
}

bool Problem::candidatesAreConflicting( const LabelPosition *lp1, const LabelPosition *lp2 ) const
{
  return pal->candidatesAreConflicting( lp1, lp2 );
}

inline Chain *Problem::chain( int seed )
{
  // Preserve the order of the search, the cost additions and all tie
  // breaks. Only materialize the winning chain for the caller.
  std::vector<ElemTrans> moves;
  std::vector<int> conflicts;
  std::vector<std::pair<int, int>> best;
  double bestDelta = std::numeric_limits<double>::max();
  double delta = 0;

  while ( seed != -1 && !pal->isCanceled() )
  {
    const int first = mFirstCandidateIndexForFeature[seed];
    const int count = mCandidateCountForFeature[seed];
    // An ejection can only target a feature outside the current chain.
    // Its active label is therefore still the one in the original solution.
    const int active = mSol.activeLabelIds[seed];
    delta -= active == -1 ? mUnlabeledCostForFeature[seed] : mLabelPositions.at( active )->cost();

    int nextSeed = -1;
    int retainedLabel = -1;
    double minDelta = std::numeric_limits<double>::max();
    for ( int i = -1; i < count; ++i )
    {
      if ( ( active == -1 && i == -1 ) || first + i == active )
        continue;

      conflicts.clear();
      const int lid = i == -1 ? -1 : first + i;
      double candidateDelta;
      if ( i == -1 )
      {
        candidateDelta = delta + mUnlabeledCostForFeature[seed];
      }
      else
      {
        const LabelPosition *lp = mLabelPositions[lid].get();
        double trial = delta;
        bool cycle = false;
        const QgsRectangle searchBounds = lp->boundingBoxForCandidateConflicts( pal );
        mActiveCandidatesIndex.intersects( searchBounds, [&]( const LabelPosition *other ) -> bool
        {
          if ( cycle )
            return false;
          if ( !candidatesAreConflicting( other, lp ) )
            return true;
          const int feature = other->getProblemFeatureId();
          for ( const ElemTrans &move : moves )
          {
            if ( move.feat == feature )
            {
              // A cycle is a normal search outcome. Stop the spatial query
              // without throwing and unwinding the entire search stack.
              cycle = true;
              return false;
            }
          }
          if ( std::find( conflicts.begin(), conflicts.end(), feature ) == conflicts.end() )
          {
            conflicts.push_back( feature );
            trial += other->cost() + mUnlabeledCostForFeature[feature];
          }
          return true;
        } );
        if ( cycle )
          continue;

        if ( conflicts.size() == 1 )
        {
          if ( trial < minDelta )
          {
            minDelta = trial;
            retainedLabel = lid;
            nextSeed = conflicts.front();
          }
          continue;
        }

        candidateDelta = delta + lp->cost();
        for ( int feature : conflicts )
          candidateDelta += mUnlabeledCostForFeature[feature];
      }

      if ( ( best.empty() && conflicts.empty() ) || candidateDelta < bestDelta )
      {
        bestDelta = candidateDelta;
        best.clear();
        for ( const ElemTrans &move : moves )
          best.emplace_back( move.feat, move.new_label );
        best.emplace_back( seed, lid );
        for ( int feature : conflicts )
          best.emplace_back( feature, -1 );
      }
    }

    if ( nextSeed == -1 || static_cast<int>( moves.size() ) > pal->mEjChainDeg )
      break;

    moves.push_back( { seed, active, retainedLabel } );
    if ( active != -1 )
      mLabelPositions.at( active )->removeFromIndex( mActiveCandidatesIndex, pal );
    mLabelPositions.at( retainedLabel )->insertIntoIndex( mActiveCandidatesIndex, pal );
    delta += mLabelPositions.at( retainedLabel )->cost();
    seed = nextSeed;
  }

  // Restore the index in the same order, even after cancellation.
  for ( const ElemTrans &move : moves )
  {
    mLabelPositions.at( move.new_label )->removeFromIndex( mActiveCandidatesIndex, pal );
    if ( move.old_label != -1 )
      mLabelPositions.at( move.old_label )->insertIntoIndex( mActiveCandidatesIndex, pal );
  }

  if ( best.empty() || pal->isCanceled() )
    return nullptr;

  auto features = std::make_unique<int[]>( best.size() );
  auto labels = std::make_unique<int[]>( best.size() );
  for ( size_t i = 0; i < best.size(); ++i )
  {
    features[i] = best[i].first;
    labels[i] = best[i].second;
  }
  return new Chain{ static_cast<int>( best.size() ), bestDelta, features.release(), labels.release() };
}


void Problem::chainSearch( QgsRenderContext & )
{
  if ( mFeatureCount == 0 )
    return;

  int i;
  bool *ok = new bool[mFeatureCount];
  int fid;
  int lid;

  Chain *retainedChain = nullptr;

  std::fill( ok, ok + mFeatureCount, false );

  // Only the active index is changed. The all-candidates index determines
  // the initial priority queue order, which must stay unchanged. With equal
  // penalties the order of multiple ejections cannot affect their sum.
  if ( pal->mRules.isEmpty() && !mUnlabeledCostForFeature.empty()
       && std::all_of( mUnlabeledCostForFeature.begin(), mUnlabeledCostForFeature.end(),
                      [this]( double cost ) { return cost == mUnlabeledCostForFeature.front(); } ) )
    mActiveCandidatesIndex.normalizeEmptyIndex();

  init_sol_falp();

  int iter = 0;

  // seed is actually the feature ID, maybe should be renamed?
  int seed;
  while ( !pal->isCanceled() )
  {
    for ( seed = ( iter + 1 ) % mFeatureCount;
          ok[seed] && seed != iter;
          seed = ( seed + 1 ) % mFeatureCount )
      ;

    // All seeds are OK
    if ( seed == iter )
    {
      break;
    }

    iter = ( iter + 1 ) % mFeatureCount;
    retainedChain = chain( seed );

    if ( retainedChain && retainedChain->delta < - EPSILON )
    {
      // apply modification
      for ( i = 0; i < retainedChain->degree; i++ )
      {
        fid = retainedChain->feat[i];
        lid = retainedChain->label[i];

        if ( mSol.activeLabelIds[fid] >= 0 )
        {
          LabelPosition *old = mLabelPositions[ mSol.activeLabelIds[fid] ].get();
          old->removeFromIndex( mActiveCandidatesIndex, pal );

          const QgsRectangle searchBounds = old->boundingBoxForCandidateConflicts( pal );
          mAllCandidatesIndex.intersects( searchBounds, [&ok, old, this]( const LabelPosition * lp ) ->bool
          {
            if ( candidatesAreConflicting( old, lp ) )
            {
              ok[lp->getProblemFeatureId()] = false;
            }

            return true;
          } );
        }

        mSol.activeLabelIds[fid] = lid;

        if ( mSol.activeLabelIds[fid] >= 0 )
        {
          mLabelPositions.at( lid )->insertIntoIndex( mActiveCandidatesIndex, pal );
        }

        ok[fid] = false;
      }
    }
    else
    {
      // no chain or the one is not good enough
      ok[seed] = true;
    }

    delete_chain( retainedChain );
  }

  delete[] ok;
}

QList<LabelPosition *> Problem::getSolution( bool returnInactive, QList<LabelPosition *> *unlabeled )
{
  QList<LabelPosition *> finalLabelPlacements;
  finalLabelPlacements.reserve( mFeatureCount );

  // loop through all features to be labeled
  for ( std::size_t i = 0; i < mFeatureCount; i++ )
  {
    const int labelId = mSol.activeLabelIds[i];
    const bool foundNonOverlappingPlacement = labelId != -1;
    const int startIndexForLabelPlacements = mFirstCandidateIndexForFeature[i];
    const bool foundCandidatesForFeature = startIndexForLabelPlacements < static_cast< int >( mLabelPositions.size() );

    if ( foundNonOverlappingPlacement )
    {
      finalLabelPlacements.push_back( mLabelPositions[ labelId ].get() ); // active labels
    }
    else if ( foundCandidatesForFeature &&
              ( returnInactive // allowing any overlapping labels regardless of where they are from
                || mLabelPositions.at( startIndexForLabelPlacements )->getFeaturePart()->feature()->overlapHandling() == Qgis::LabelOverlapHandling::AllowOverlapIfRequired // allowing overlapping labels for the layer
                || mLabelPositions.at( startIndexForLabelPlacements )->getFeaturePart()->alwaysShow() ) ) // allowing overlapping labels for the feature
    {
      finalLabelPlacements.push_back( mLabelPositions[ startIndexForLabelPlacements ].get() ); // unplaced label
    }
    else if ( unlabeled )
    {
      // need to be careful here -- if the next feature's start id is the same as this one, then this feature had no candidates!
      if ( foundCandidatesForFeature && ( i == mFeatureCount - 1 || startIndexForLabelPlacements != mFirstCandidateIndexForFeature[i + 1] ) )
        unlabeled->push_back( mLabelPositions[ startIndexForLabelPlacements ].get() );
    }
  }

  // unlabeled features also include those with no candidates
  if ( unlabeled )
  {
    unlabeled->reserve( mPositionsWithNoCandidates.size() );
    for ( const std::unique_ptr< LabelPosition > &position : mPositionsWithNoCandidates )
      unlabeled->append( position.get() );
  }

  return finalLabelPlacements;
}
